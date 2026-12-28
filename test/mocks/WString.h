// The parts of Arduino's String that DrawingStore uses
#pragma once
#include <string>
struct String {
  std::string s;
  String(const char *c = ""): s(c) {}
  String(const std::string &c): s(c) {}
  unsigned int length() const { return s.size(); }
  char operator[](unsigned int i) const { return s[i]; }
  bool operator==(const char *c) const { return s == c; }
  bool endsWith(const char *c) const { std::string e(c); return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0; }
  bool startsWith(const char *c) const { return s.rfind(c, 0) == 0; }
  String substring(int from, int to) const { return s.substr(from, to - from); }
  void replace(const char *from, const char *to){
    std::string f(from), t(to);
    for(size_t i = 0; (i = s.find(f, i)) != std::string::npos; i += t.size()) s.replace(i, f.size(), t);
  }
};
inline String operator+(const String &a, const String &b){ return a.s + b.s; }
