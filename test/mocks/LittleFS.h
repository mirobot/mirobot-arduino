// Files are kept in memory
#pragma once
#include <map>
#include "WString.h"

struct FSInfo { size_t totalBytes, usedBytes; };
extern std::map<std::string, std::string> mockFiles;
extern bool mockMounted;
extern size_t mockSpace;    // for all of the files
extern int mockOpenFiles;

struct File {
  std::string path;
  bool isOpen = false;
  explicit operator bool() const { return isOpen; }
  void close(){ if(isOpen) mockOpenFiles--; isOpen = false; }
  size_t write(const uint8_t *data, size_t len){
    size_t used = 0;
    for(auto &f : mockFiles) used += f.second.size();
    if(!isOpen || used + len > mockSpace) return 0;
    mockFiles[path].append((const char *)data, len);
    return len;
  }
};
struct Dir {
  std::map<std::string, std::string> found;
  std::map<std::string, std::string>::iterator it;
  bool started = false;
  bool next(){ if(!started){ it = found.begin(); started = true; }else ++it; return it != found.end(); }
  String fileName(){ return it->first; }
  size_t fileSize(){ return it->second.size(); }
};
struct MockLittleFS {
  bool info(FSInfo &i){
    if(!mockMounted) return false;
    i = {mockSpace, 0};
    for(auto &f : mockFiles) i.usedBytes += f.second.size();
    return true;
  }
  bool exists(const String &p){ return mockFiles.count(p.s); }
  bool remove(const String &p){ return mockFiles.erase(p.s); }
  bool mkdir(const char *){ return true; }
  bool rename(const String &from, const String &to){
    if(!exists(from)) return false;
    std::string content = mockFiles[from.s];
    mockFiles.erase(from.s);
    mockFiles[to.s] = content;
    return true;
  }
  File open(const char *p, const char *){ File f; f.path = p; f.isOpen = true; mockOpenFiles++; mockFiles[p] = ""; return f; }
  Dir openDir(const char *p){
    Dir d; std::string prefix = std::string(p) + "/";
    for(auto &f : mockFiles) if(f.first.compare(0, prefix.size(), prefix) == 0) d.found[f.first.substr(prefix.size())] = f.second;
    return d;
  }
};
extern MockLittleFS LittleFS;
