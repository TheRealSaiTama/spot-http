#pragma once
#include <string>
#include <unordered_map>

inline std::string to_lower(std::string s){ for(char& c: s) c = (char)tolower((unsigned char)c); return s; }

inline std::string trim(const std::string& s){
  size_t i=0,j=s.size(); while(i<j && (unsigned char)s[i]<=32) ++i; while(j>i && (unsigned char)s[j-1]<=32) --j; return s.substr(i,j-i);
}

inline std::string mime_for(const std::string& p){
  auto pos = p.find_last_of('.');
  std::string e = pos==std::string::npos ? "" : to_lower(p.substr(pos+1));
  static const std::unordered_map<std::string,std::string> m = {
    {"html","text/html; charset=utf-8"},{"htm","text/html; charset=utf-8"},{"css","text/css"},
    {"js","application/javascript"},{"json","application/json"},{"png","image/png"},
    {"jpg","image/jpeg"},{"jpeg","image/jpeg"},{"gif","image/gif"},{"svg","image/svg+xml"},
    {"txt","text/plain; charset=utf-8"},{"ico","image/x-icon"},{"wasm","application/wasm"}
  };
  auto it=m.find(e); return it==m.end() ? "application/octet-stream" : it->second;
}

inline bool has_dotdot(const std::string& s){
  for(size_t i=0;i+2<=s.size();++i) if(s[i]=='.'&&s[i+1]=='.') return true; return false;
}
