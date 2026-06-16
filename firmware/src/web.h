#pragma once
//
// web.h — On-device HTTP server (synchronous WebServer on :80).
//
// Endpoints:
//   GET /                       single-page HTML+JS dashboard (embedded, offline)
//   GET /api/now                current reading as JSON
//   GET /api/history?range=24h  decimated history for the range (24h/7d/30d/all)
//   GET /api/stats?range=24h    min/max/avg over the range
//
// History is decimated firmware-side to <= ~720 points and streamed in chunks
// so we never build a giant String (no PSRAM; ~300 KB heap — HANDOFF gotcha #9).

#include <Arduino.h>

void web_begin();
void web_tick();  // call server.handleClient() from loop()
