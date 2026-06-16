#pragma once
//
// store.h — Fixed-size circular history of samples on LittleFS.
//
// Layout of /historico.bin:
//   [64-byte header: magic, version, capacity, write_index, count]
//   [Sample 0][Sample 1]...[Sample capacity-1]   (written circularly)
//
// Each Sample is 8 bytes. write_index/count are authoritative in RAM and
// checkpointed to the header every STORE_CHECKPOINT appends (to spare the
// header sector from a write every minute — see HANDOFF §6 wear note). Sample
// payload is flushed on every append so data is durable; only the index may
// lag by < STORE_CHECKPOINT entries across an unclean power loss.

#include <Arduino.h>

struct Sample {            // 8 bytes, packed naturally (4 + 2 + 2)
    uint32_t ts;           // epoch UTC seconds (from NTP)
    int16_t  t_centi;      // temperature in centi-°C  (2150 = 21.50 °C)
    int16_t  rh_centi;     // humidity in centi-%       (4830 = 48.30 %)
};

// Mount LittleFS and open/create the history file. Returns true on success.
bool store_begin();

// Append one sample (circular overwrite once full). Returns true on success.
bool store_append(const Sample& s);

// Number of valid samples currently stored (0..capacity).
uint32_t store_count();

// Total capacity in samples.
uint32_t store_capacity();

// Fetch a sample by logical index, where 0 is the oldest. Returns false if the
// index is out of range. Used by dump and by the web decimator.
bool store_get(uint32_t logical_index, Sample& out);

// Read up to max_points samples starting at start_logical, spaced by `stride`
// logical positions, into `out`. Keeps the file open for the whole batch (so
// the web layer can decimate a large range cheaply). Returns the count written.
uint32_t store_decimate(uint32_t start_logical, uint32_t stride,
                        uint32_t max_points, Sample* out);

// Binary search for the first logical index whose timestamp is >= ts_min.
// Assumes timestamps are non-decreasing (they are: appends are chronological).
// Returns store_count() if no such sample exists.
uint32_t store_lower_bound(uint32_t ts_min);

// Force-persist the in-RAM index to the header (call before reset/wipe).
void store_checkpoint();

// Erase all history (re-initialises the file with an empty header).
void store_wipe();
