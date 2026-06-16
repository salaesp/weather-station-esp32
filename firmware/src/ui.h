#pragma once
//
// ui.h — Renders the current temperature/humidity to the e-paper.
//
// Refreshes on a timer (slow-changing data: every few minutes is plenty and is
// gentle on the panel). Does a full refresh periodically to clear ghosting from
// the faster partial refreshes (HANDOFF gotcha #7).

#include <Arduino.h>

void ui_begin();
bool ui_due();
void ui_refresh();
