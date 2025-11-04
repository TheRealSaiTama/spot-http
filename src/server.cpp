#include "server.hpp"
#include "http.hpp"
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <string>
#include <unordered_map>
#include <vector>
#include <optional>
#include <iostream>

struct conn {
  int fd{-1};
  std::string rbuf;
  std::string wbuf;
  int file_fd{-1};
  off_t file_off{0};
  off_t file_len{0};
  bool keep{true};
  bool head{false};
  bool want_write{false};
};

static int set_nb(int fd){
  int f = fcntl(fd,F_GETFL,0); if(f<0) return -1; return fcntl(fd,F_SETFL,f|O_NONBLOCK);
}

static ssize_t send_all(int fd, std::string& buf){
  if(buf.empty()) return 0;
  ssize_t n = send(fd, buf.data(), buf.size(), 0);
  if(n>0) buf.erase(0,(size_t)n);
  return n;
}

static std::optional<std::unordered_map<std::string,std::string>> parse_headers(const std::string& s, size_t start, size_t end){
  std::unordered_map<std::string,std::string> h;
  size_t i=start;
  while(i<end){
    size_t e = s.find("\r\n", i);
    if(e==std::string::npos) return std::nullopt;
    if(e==i) break;
    size_t c = s.find(':', i);
    if(c==std::string::npos || c>e) return std::nullopt;
    std::string k = to_lower(trim(s.substr(i, c-i)));
    std::string v = trim(s.substr(c+1, e-(c+1)));
    h[k]=v;
    i = e+2;
  }
  return h;
}

static bool parse_request(conn& c, std::string& method, std::string& target, std::string& version, std::unordered_map<std::string,std::string>& hdrs){
  size_t p = c.rbuf.find("\r\n\r\n");
  if(p==std::string::npos) return false;
  size_t e = c.rbuf.find("\r\n");
  if(e==std::string::npos) return false;
  std::string line = c.rbuf.substr(0,e);
  size_t sp1 = line.find(' '); if(sp1==std::string::npos) return false;
  size_t sp2 = line.find(' ', sp1+1); if(sp2==std::string::npos) return false;
  method = line.substr(0,sp1);
  target = line.substr(sp1+1, sp2-sp1-1);
  version = line.substr(sp2+1);
  auto h = parse_headers(c.rbuf, e+2, p+2);
  if(!h) return false;
  hdrs = *h;
  c.rbuf.erase(0, p+4);
  return true;
}

static std::string resp_headers(int code, const std::string& msg, const std::string& ct, size_t len, bool keep){
  std::string s;
  s += "HTTP/1.1 " + std::to_string(code) + " " + msg + "\r\n";
  s += "Content-Length: " + std::to_string(len) + "\r\n";
  s += "Content-Type: " + ct + "\r\n";
  s += std::string("Connection: ") + (keep ? "keep-alive" : "close") + "\r\n";
  s += "\r\n";
  return s;
}

static void close_conn(conn& c){
  if(c.file_fd!=-1){ close(c.file_fd); c.file_fd=-1; }
  if(c.fd!=-1){ close(c.fd); c.fd=-1; }
}

static void serve_404(conn& c){
  static const std::string body = "<h1>404 Not Found</h1>";
  c.wbuf = resp_headers(404,"Not Found","text/html; charset=utf-8",body.size(),false);
  if(!c.head) c.wbuf += body;
  c.keep = false;
  c.want_write = true;
}

static void serve_file(conn& c, const std::string& full, bool head, bool keep){
  struct stat st;
  if(stat(full.c_str(), &st)<0 || !S_ISREG(st.st_mode)){ serve_404(c); return; }
  int fd = open(full.c_str(), O_RDONLY);
  if(fd<0){ serve_404(c); return; }
  c.file_fd = fd;
  c.file_off = 0;
  c.file_len = st.st_size;
  std::string ct = mime_for(full);
  c.wbuf = resp_headers(200,"OK",ct,(size_t)st.st_size,keep);
  c.head = head;
  c.keep = keep;
  c.want_write = true;
}

static void handle_request(conn& c, const std::string& doc_root){
  std::string method,target,version; std::unordered_map<std::string,std::string> hdrs;
  if(!parse_request(c,method,target,version,hdrs)) return;
  c.keep = true;
  auto it = hdrs.find("connection");
  if(it!=hdrs.end() && to_lower(it->second)=="close") c.keep=false;
  bool head = (method=="HEAD");
  if(!(method=="GET"||head)){ c.keep=false; serve_404(c); return; }
  std::string path = target;
  size_t q = path.find('?');
  if(q!=std::string::npos) path.erase(q);
  if(path.empty()) path="/";
  if(has_dotdot(path)){ serve_404(c); return; }
  if(path.back()=='/') path += "index.html";
  std::string full = doc_root + path;
  serve_file(c, full, head, c.keep);
}

int run_server(int port, const std::string& doc_root){
  int lfd = socket(AF_INET, SOCK_STREAM, 0);
  if(lfd<0) return 1;
  int one=1;
  setsockopt(lfd,SOL_SOCKET,SO_REUSEADDR,&one,sizeof(one));
  sockaddr_in addr{}; addr.sin_family=AF_INET; addr.sin_addr.s_addr=INADDR_ANY; addr.sin_port=htons((uint16_t)port);
  if(bind(lfd,(sockaddr*)&addr,sizeof(addr))<0) return 2;
  if(listen(lfd, 4096)<0) return 3;
  set_nb(lfd);
  int ep = epoll_create1(0);
  if(ep<0) return 4;
  epoll_event ev{}; ev.events=EPOLLIN; ev.data.fd=lfd; epoll_ctl(ep, EPOLL_CTL_ADD, lfd, &ev);
  std::unordered_map<int,conn> conns;
  std::cout << "spot-http listening on 0.0.0.0:" << port << " serving " << doc_root << std::endl;
  std::vector<epoll_event> evs(1024);
  while(true){
    int n = epoll_wait(ep, evs.data(), (int)evs.size(), -1);
    if(n<0){ if(errno==EINTR) continue; break; }
    for(int i=0;i<n;++i){
      int fd = evs[i].data.fd;
      uint32_t evf = evs[i].events;
      if(fd==lfd){
        while(true){
          sockaddr_in ca{}; socklen_t cl=sizeof(ca);
          int cfd = accept(lfd,(sockaddr*)&ca,&cl);
          if(cfd<0){ if(errno==EAGAIN||errno==EWOULDBLOCK) break; else break; }
          set_nb(cfd);
          setsockopt(cfd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
          epoll_event cev{}; cev.events=EPOLLIN|EPOLLRDHUP; cev.data.fd=cfd; epoll_ctl(ep,EPOLL_CTL_ADD,cfd,&cev);
          conn c; c.fd=cfd; conns[cfd]=std::move(c);
        }
      }else{
        auto itc = conns.find(fd);
        if(itc==conns.end()) continue;
        conn& c = itc->second;
        if(evf & (EPOLLHUP|EPOLLRDHUP|EPOLLERR)){ close_conn(c); conns.erase(itc); continue; }
        if(evf & EPOLLIN){
          char buf[8192];
          while(true){
            ssize_t r = recv(fd, buf, sizeof(buf), 0);
            if(r>0){ c.rbuf.append(buf,(size_t)r); }
            if(r==0){ close_conn(c); conns.erase(itc); break; }
            if(r<0){ if(errno==EAGAIN||errno==EWOULDBLOCK) break; close_conn(c); conns.erase(itc); break; }
          }
          if(itc==conns.end()) continue;
          if(c.wbuf.empty() && c.file_fd==-1) handle_request(c, doc_root);
          if(c.want_write){
            epoll_event wev{}; wev.events=EPOLLOUT|EPOLLRDHUP; wev.data.fd=fd; epoll_ctl(ep,EPOLL_CTL_MOD,fd,&wev);
          }
        }
        if(evf & EPOLLOUT){
          if(!c.wbuf.empty()){
            ssize_t s = send_all(fd, c.wbuf);
            if(s<0 && !(errno==EAGAIN||errno==EWOULDBLOCK)){ close_conn(c); conns.erase(itc); continue; }
          }
          if(c.wbuf.empty() && c.file_fd!=-1 && !c.head){
            while(c.file_off < c.file_len){
              ssize_t nsend = sendfile(fd, c.file_fd, &c.file_off, (size_t)(c.file_len - c.file_off));
              if(nsend<0){ if(errno==EAGAIN||errno==EWOULDBLOCK) break; close_conn(c); conns.erase(itc); goto nxt; }
              if(nsend==0) break;
            }
          }
          if(c.wbuf.empty() && (c.head || c.file_off>=c.file_len)){
            if(c.file_fd!=-1){ close(c.file_fd); c.file_fd=-1; }
            if(c.keep){
              c.head=false; c.want_write=false; c.file_off=0; c.file_len=0; c.rbuf.clear();
              epoll_event rev{}; rev.events=EPOLLIN|EPOLLRDHUP; rev.data.fd=fd; epoll_ctl(ep,EPOLL_CTL_MOD,fd,&rev);
            }else{
              close_conn(c); conns.erase(itc);
            }
          }
        }
      }
      nxt:;
    }
  }
  close(lfd);
  close(ep);
  return 0;
}

int main(int argc, char** argv){
  int port = 8080;
  std::string root = "./public";
  if(argc>1) port = std::stoi(argv[1]);
  if(argc>2) root = argv[2];
  return run_server(port, root);
}
