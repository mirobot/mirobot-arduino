#ifndef __DrawingStore_h__
#define __DrawingStore_h__

/*
  Keeps drawings in the same flash as the web pages, so that they can be used from any browser.

    GET    /drawings            lists them, as [{"name": "House", "size": 1234}]
    GET    /drawings?name=House returns one
    PUT    /drawings?name=House saves the body of the request, replacing any with the same name
    DELETE /drawings?name=House

  Uploading the data folder replaces everything in the flash, including the drawings.
*/

#define DRAWING_MAX_NAME 27       // bytes. LittleFS allows 31 and we add .txt
#define DRAWING_MAX_SIZE 102400   // bytes
#define DRAWING_SPARE_SPACE 32768 // bytes to leave free

// Call this before the web server starts, because Marceau handles every address that's left
void beginDrawingStore();

#endif
