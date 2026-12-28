#ifndef __WebCache_h__
#define __WebCache_h__

/*
  Lets browsers keep the web pages which are built into the sketch, so that switching between apps
  doesn't download them all again. Mirobot doesn't have much memory, and drops connections if it runs out.

  Their addresses have a version in them which changes when they do. The files in the data folder can
  be older than the sketch if it hasn't been uploaded, so browsers still have to check those.
*/

// Call this before the web server starts
void beginWebCache();

#endif
