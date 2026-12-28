// Just enough of the web server to send requests to a handler
#pragma once
#include <functional>
#include "LittleFS.h"
enum { HTTP_GET = 1, HTTP_PUT = 2, HTTP_DELETE = 4, HTTP_POST = 8 };
struct AsyncWebServerResponse {
  int status = 200;
  int code() const { return status; }
  std::string type, body;
  std::map<std::string, std::string> headers;
  void addHeader(const char *name, const char *value){ headers[name] = value; }
};
struct AsyncResponseStream: AsyncWebServerResponse {
  void print(const char *t){ body += t; }
  void print(const String &t){ body += t.s; }
  void print(unsigned long n){ body += std::to_string(n); }
};
struct AsyncWebParameter { String v; const String &value() const { return v; } };
struct AsyncWebServerRequest {
  int m; String u; std::map<std::string, AsyncWebParameter> params;
  AsyncWebServerResponse reply;
  int replies = 0;
  std::function<void()> disconnected;
  AsyncWebServerResponse *getResponse(){ return replies ? &reply : nullptr; }
  int method() const { return m; }
  const String &url() const { return u; }
  bool hasParam(const char *n) const { return params.count(n); }
  const AsyncWebParameter *getParam(const char *n) const { return &params.at(n); }
  void onDisconnect(std::function<void()> fn){ disconnected = fn; }
  void send(int code, const char *type = "", const char *body = ""){ reply.status = code; reply.type = type; reply.body = body; replies++; }
  void send(AsyncWebServerResponse *r){ reply = *r; delete r; replies++; }
  AsyncWebServerResponse *beginResponse(MockLittleFS &, const String &path, const char *type){
    auto r = new AsyncWebServerResponse; r->type = type; r->body = mockFiles.at(path.s); return r;
  }
  AsyncResponseStream *beginResponseStream(const char *type){ auto r = new AsyncResponseStream; r->type = type; return r; }
};
struct AsyncWebHandler {
  virtual ~AsyncWebHandler(){}
  virtual bool canHandle(AsyncWebServerRequest *) const { return false; }
  virtual void handleRequest(AsyncWebServerRequest *){}
  virtual void handleBody(AsyncWebServerRequest *, uint8_t *, size_t, size_t, size_t){}
  virtual bool isRequestHandlerTrivial() const { return true; }
};
typedef std::function<void()> ArMiddlewareNext;
struct AsyncWebServer {
  std::function<void(AsyncWebServerRequest *, ArMiddlewareNext)> middleware;
  void addMiddleware(decltype(middleware) fn){ middleware = fn; }
  AsyncWebHandler *handler; AsyncWebServer(int){} void addHandler(AsyncWebHandler *h){ handler = h; } };
