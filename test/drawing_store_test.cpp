// Tests saving drawings on Mirobot and what browsers can cache, with a pretend web server and flash. Use test/run.sh to build and run it
#include "Arduino.h"
#include "ESPAsyncWebServer.h"
#include "../src/lib/DrawingStore.h"
#include "../src/lib/WebCache.h"

std::map<std::string, std::string> mockFiles;
bool mockMounted = true;
size_t mockSpace = 500000;
int mockOpenFiles = 0;
MockLittleFS LittleFS;
AsyncWebServer server(80);

int failures = 0;
void check(bool ok, const char *what){
  if(!ok) failures++;
  printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

struct Request: AsyncWebServerRequest {
  size_t sent = 0;
  std::string content;
  Request(int method, const char *name = NULL, std::string body = "", const char *url = "/drawings"){
    m = method; u = url; content = body;
    if(name) params["name"].v = name;
  }
  // Send some of the body
  void send(size_t bytes){
    size_t n = std::min(bytes, content.size() - sent);
    server.handler->handleBody(this, (uint8_t *)&content[sent], n, sent, content.size());
    sent += n;
  }
  int finish(){
    while(sent < content.size()) send(1000);
    server.handler->handleRequest(this);
    int code = replies == 1 ? reply.code() : -1;
    disconnect();
    return code;
  }
  void disconnect(){ if(disconnected) disconnected(); disconnected = nullptr; }
};
int request(int method, const char *name = NULL, std::string body = ""){ return Request(method, name, body).finish(); }
std::string list(){ Request r(HTTP_GET); return r.finish() == 200 ? r.reply.body : "failed"; }
std::string load(const char *name){ Request r(HTTP_GET, name); return r.finish() == 200 ? r.reply.body : "failed"; }

// What the browser is told about keeping a file
std::string cache(const char *url, bool version, int code = 200){
  Request r(HTTP_GET, NULL, "", url);
  if(version) r.params["v"].v = "12345678";
  server.middleware(&r, [&](){ r.AsyncWebServerRequest::send(code); });
  return r.reply.headers["Cache-Control"];
}

int main(){
  beginDrawingStore();
  std::string big(50000, 'x');
  Request other(HTTP_GET, NULL, "", "/index.html"), post(HTTP_POST);
  check(!server.handler->canHandle(&other) && !server.handler->canHandle(&post), "leaves other addresses for Marceau");
  check(!server.handler->isRequestHandlerTrivial(), "asks for the body");

  check(list() == "[]", "empty to begin with");
  check(request(HTTP_PUT, "House", big) == 200 && load("House") == big, "saves and loads");
  check(request(HTTP_PUT, "Zo\xc3\xab's \"star\"", "<svg/>") == 200, "names can have accents and quotes");
  check(list() == "[{\"name\":\"House\",\"size\":50000},{\"name\":\"Zo\xc3\xab's \\\"star\\\"\",\"size\":6}]", "lists them");
  check(request(HTTP_PUT, "House", "new") == 200 && load("House") == "new", "replaces one with the same name");
  { Request r(HTTP_GET, "House"); r.finish(); check(r.reply.type == "text/plain; charset=utf-8" && r.reply.headers["X-Content-Type-Options"] == "nosniff", "browsers won't run what's in a drawing"); }

  for(const char *bad : {"", "../a/python", "a\\b", "a\nb", "1234567890123456789012345678"})
    check(request(HTTP_PUT, bad, "x") == 400 && request(HTTP_GET, bad) == 400 && request(HTTP_DELETE, bad) == 400, "refuses bad names");
  check(request(HTTP_PUT, "123456789012345678901234567", "x") == 200, "allows the longest name");
  check(request(HTTP_DELETE, "123456789012345678901234567") == 200, "deletes");
  check(request(HTTP_DELETE, "missing") == 404 && request(HTTP_GET, "missing") == 404, "says when it doesn't exist");
  check(request(HTTP_PUT, "empty") == 400 && request(HTTP_PUT) == 400 && request(HTTP_DELETE) == 400, "refuses requests with something missing");
  check(request(HTTP_PUT, "House", std::string(DRAWING_MAX_SIZE + 1, 'x')) == 413, "refuses ones that are too big");
  check(load("House") == "new", "and keeps the old one");

  // Losing the connection
  { Request r(HTTP_PUT, "House", big); r.send(1000); r.send(1000); r.disconnect(); }
  check(load("House") == "new" && !mockFiles.count("/drawing.tmp") && !mockOpenFiles, "keeps the old one if the connection is lost");
  // Two at once
  {
    Request first(HTTP_PUT, "first", big), second(HTTP_PUT, "second", "y");
    first.send(1000);
    check(second.finish() == 503, "refuses a second one at the same time");
    check(first.finish() == 200 && load("first") == big && load("second") == "failed", "and the first is fine");
  }
  // Running out of space
  mockSpace = 100000;
  check(request(HTTP_PUT, "House", std::string(40000, 'x')) == 507, "refuses if there isn't space");
  {
    Request r(HTTP_PUT, "House", std::string(10000, 'x'));
    r.send(1000);
    mockSpace = 51500;
    check(r.finish() == 507 && load("House") == "new" && !mockFiles.count("/drawing.tmp"), "keeps the old one if it runs out part way through");
    mockSpace = 500000;
  }
  check(request(HTTP_PUT, "House", "newer") == 200 && load("House") == "newer", "can save again afterwards");
  mockMounted = false;
  check(request(HTTP_GET) == 503 && request(HTTP_PUT, "House", "x") == 503, "says when the data folder hasn't been uploaded");
  check(!mockOpenFiles, "every file gets closed");

  beginWebCache();
  check(cache("/base.js", true) == "public, max-age=31536000, immutable", "browsers keep the pages that are built in");
  check(cache("/base.js", true, 404) == "" && cache("/base.js", true, 503) == "", "but not errors");
  check(cache("/", false) == "no-cache" && cache("/index.html", false) == "no-cache", "or the page with the versions in");
  check(cache("/a/python.js", true) == "" && cache("/drawings", false) == "", "files in the flash are left alone");
  check(cache("/favicon.ico", false) == "public, max-age=86400", "icons are kept for a day");

  printf(failures ? "\n%d FAILED\n" : "\nAll passed\n", failures);
  return failures ? 1 : 0;
}
