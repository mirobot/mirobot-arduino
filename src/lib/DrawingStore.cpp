#ifdef ESP8266
#include "Arduino.h"
#include <LittleFS.h>
// This can't be included in the same file as Marceau. See MarceauWeb.h
#include <ESPAsyncWebServer.h>
#include "DrawingStore.h"

#define DRAWING_DIR "/drawings"
#define DRAWING_TEMP "/drawing.tmp"

// This belongs to Marceau
extern AsyncWebServer server;

// Drawings are saved as .txt so that the browser never runs anything that's in them
static String drawingPath(const String &name){
  return String(DRAWING_DIR "/") + name + ".txt";
}

static bool validName(const String &name){
  if(name.length() == 0 || name.length() > DRAWING_MAX_NAME) return false;
  for(unsigned int i = 0; i < name.length(); i++){
    uint8_t c = name[i];
    if(c < 32 || c == 127 || c == '/' || c == '\\') return false;
  }
  return true;
}

class DrawingHandler: public AsyncWebHandler {
  public:
    bool canHandle(AsyncWebServerRequest *request) const override {
      return request->url() == "/drawings" &&
        (request->method() == HTTP_GET || request->method() == HTTP_PUT || request->method() == HTTP_DELETE);
    }

    // Otherwise we don't get the body
    bool isRequestHandlerTrivial() const override { return false; }

    // This is called with each piece of the drawing as it arrives. Problems are reported at the end,
    // because the browser doesn't see the reply if we give up part way through
    void handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) override {
      if(request->method() != HTTP_PUT) return;
      if(index == 0 && !saving) start(request, total);
      if(saving != request || status != 200) return;
      if(file.write(data, len) == len){
        received += len;
      }else{
        status = 507;
      }
    }

    void handleRequest(AsyncWebServerRequest *request) override {
      FSInfo info;
      if(!LittleFS.info(info)) return reply(request, 503);
      if(!request->hasParam("name")){
        if(request->method() == HTTP_GET) return list(request);
        return reply(request, 400);
      }
      if(request->method() == HTTP_PUT) return finish(request);

      String name = request->getParam("name")->value();
      if(!validName(name)) return reply(request, 400);
      String path = drawingPath(name);
      if(!LittleFS.exists(path)) return reply(request, 404);
      if(request->method() == HTTP_DELETE) return reply(request, LittleFS.remove(path) ? 200 : 500);
      send(request, request->beginResponse(LittleFS, path, "text/plain; charset=utf-8"));
    }

  private:
    // There's only enough memory to save one at a time
    AsyncWebServerRequest *saving = nullptr;
    File file;
    size_t received = 0;
    size_t expected = 0;
    int status = 200;

    void start(AsyncWebServerRequest *request, size_t total){
      saving = request;
      received = 0;
      expected = total;
      status = 200;
      // Tidy up if the connection is lost part way through
      request->onDisconnect([this, request](){ if(saving == request) discard(); });

      FSInfo info;
      if(!request->hasParam("name") || !validName(request->getParam("name")->value())){
        status = 400;
      }else if(total > DRAWING_MAX_SIZE){
        status = 413;
      }else if(!LittleFS.info(info)){
        status = 503;
      }else if(info.totalBytes - info.usedBytes < total + DRAWING_SPARE_SPACE){
        status = 507;
      }else{
        // Any existing drawing is left alone until all of the new one has been saved
        file = LittleFS.open(DRAWING_TEMP, "w");
        if(!file) status = 500;
      }
    }

    void discard(){
      if(file) file.close();
      LittleFS.remove(DRAWING_TEMP);
      saving = nullptr;
    }

    void finish(AsyncWebServerRequest *request){
      if(!saving) return reply(request, 400); // there wasn't a body
      if(saving != request) return reply(request, 503);
      if(status == 200 && received != expected) status = 400;
      if(status == 200){
        file.close();
        LittleFS.mkdir(DRAWING_DIR);
        if(!LittleFS.rename(DRAWING_TEMP, drawingPath(request->getParam("name")->value()))) status = 500;
      }
      int result = status;
      discard();
      reply(request, result);
    }

    void list(AsyncWebServerRequest *request){
      AsyncResponseStream *response = request->beginResponseStream("application/json");
      if(!response) return request->send(503);
      Dir dir = LittleFS.openDir(DRAWING_DIR);
      bool first = true;
      response->print("[");
      while(dir.next()){
        String name = dir.fileName();
        if(!name.endsWith(".txt")) continue;
        name = name.substring(0, name.length() - 4);
        name.replace("\"", "\\\"");
        if(!first) response->print(",");
        first = false;
        response->print("{\"name\":\"");
        response->print(name);
        response->print("\",\"size\":");
        response->print((unsigned long)dir.fileSize());
        response->print("}");
      }
      response->print("]");
      send(request, response);
    }

    void reply(AsyncWebServerRequest *request, int code){
      request->send(code, "text/plain", code == 200 ? "OK" : "Error");
    }

    void send(AsyncWebServerRequest *request, AsyncWebServerResponse *response){
      if(!response) return request->send(503);
      response->addHeader("Cache-Control", "no-store");
      response->addHeader("X-Content-Type-Options", "nosniff");
      request->send(response);
    }
};

void beginDrawingStore(){
  server.addHandler(new DrawingHandler());
}

#endif
