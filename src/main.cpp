// main.cpp
#include <csignal>
#include <atomic>
std::atomic<bool> stop{false};
void on_sig(int){ stop = true; }

int main(int argc,char**argv){
  // ... parse args (port/docroot) ...
  std::signal(SIGINT,  on_sig);
  std::signal(SIGTERM, on_sig);
  HttpServer s(doc, ip, port);
  s.run([&]{ return stop.load(); });  // or expose s.stop() from signal handler
  return 0;
}
