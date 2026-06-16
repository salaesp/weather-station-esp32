// store.cpp — LittleFS circular sample history. See store.h.

#include "store.h"
#include <LittleFS.h>

static const char*    PATH            = "/historico.bin";
static const uint32_t MAGIC           = 0x31545357;  // "WST1" little-endian
static const uint16_t VERSION         = 1;
static const uint32_t HEADER_SIZE     = 64;
static const int      STORE_CHECKPOINT = 30;          // persist index every N appends

// Capacity in samples. 500000 * 8 B = 4.0 MB payload, comfortably inside the
// ~4.9 MB data partition; ~347 days at 1 sample/min, years at 5 min.
static const uint32_t CAPACITY        = 500000;

static bool     mounted     = false;
static uint32_t s_write_idx = 0;
static uint32_t s_count     = 0;
static int      since_ckpt  = 0;

// On-disk header is 64 bytes; we use the first 18 and zero the rest.
static void write_header(File& f) {
    uint8_t hdr[HEADER_SIZE];
    memset(hdr, 0, sizeof(hdr));
    memcpy(&hdr[0],  &MAGIC,       4);
    memcpy(&hdr[4],  &VERSION,     2);
    memcpy(&hdr[6],  &CAPACITY,    4);
    memcpy(&hdr[10], &s_write_idx, 4);
    memcpy(&hdr[14], &s_count,     4);
    f.seek(0, SeekSet);
    f.write(hdr, sizeof(hdr));
}

static bool create_empty() {
    File f = LittleFS.open(PATH, "w");
    if (!f) {
        Serial.println("store: create failed");
        return false;
    }
    s_write_idx = 0;
    s_count     = 0;
    write_header(f);
    f.close();
    Serial.printf("store: created '%s' (capacity %u)\n", PATH, CAPACITY);
    return true;
}

bool store_begin() {
    if (!mounted) {
        // format-on-fail so a fresh device comes up clean.
        if (!LittleFS.begin(true)) {
            Serial.println("store: LittleFS mount failed");
            return false;
        }
        mounted = true;
    }

    if (!LittleFS.exists(PATH)) {
        return create_empty();
    }

    File f = LittleFS.open(PATH, "r+");
    if (!f) return create_empty();

    uint8_t hdr[HEADER_SIZE];
    if (f.read(hdr, sizeof(hdr)) != (int)sizeof(hdr)) {
        f.close();
        return create_empty();
    }
    uint32_t magic, cap, widx, cnt;
    uint16_t ver;
    memcpy(&magic, &hdr[0],  4);
    memcpy(&ver,   &hdr[4],  2);
    memcpy(&cap,   &hdr[6],  4);
    memcpy(&widx,  &hdr[10], 4);
    memcpy(&cnt,   &hdr[14], 4);
    f.close();

    if (magic != MAGIC || ver != VERSION || cap != CAPACITY) {
        Serial.println("store: header mismatch, reinitialising");
        return create_empty();
    }
    s_write_idx = (widx < CAPACITY) ? widx : 0;
    s_count     = (cnt  <= CAPACITY) ? cnt  : CAPACITY;
    Serial.printf("store: opened, count=%u write_idx=%u\n", s_count, s_write_idx);
    return true;
}

bool store_append(const Sample& s) {
    if (!mounted) return false;
    File f = LittleFS.open(PATH, "r+");
    if (!f) return false;

    uint32_t offset = HEADER_SIZE + s_write_idx * sizeof(Sample);
    f.seek(offset, SeekSet);
    size_t n = f.write((const uint8_t*)&s, sizeof(Sample));

    s_write_idx = (s_write_idx + 1) % CAPACITY;
    if (s_count < CAPACITY) s_count++;

    if (++since_ckpt >= STORE_CHECKPOINT) {
        write_header(f);
        since_ckpt = 0;
    }
    f.close();  // flushes
    return n == sizeof(Sample);
}

uint32_t store_count()    { return s_count; }
uint32_t store_capacity() { return CAPACITY; }

bool store_get(uint32_t logical_index, Sample& out) {
    if (!mounted || logical_index >= s_count) return false;

    // Physical slot: when full, the oldest sits at write_index and we wrap.
    uint32_t phys;
    if (s_count < CAPACITY) {
        phys = logical_index;
    } else {
        phys = (s_write_idx + logical_index) % CAPACITY;
    }
    File f = LittleFS.open(PATH, "r");
    if (!f) return false;
    f.seek(HEADER_SIZE + phys * sizeof(Sample), SeekSet);
    int n = f.read((uint8_t*)&out, sizeof(Sample));
    f.close();
    return n == (int)sizeof(Sample);
}

uint32_t store_decimate(uint32_t start_logical, uint32_t stride,
                        uint32_t max_points, Sample* out) {
    if (!mounted || start_logical >= s_count || stride == 0) return 0;
    File f = LittleFS.open(PATH, "r");
    if (!f) return 0;

    uint32_t written = 0;
    for (uint32_t logical = start_logical;
         logical < s_count && written < max_points;
         logical += stride) {
        uint32_t phys = (s_count < CAPACITY) ? logical
                                             : (s_write_idx + logical) % CAPACITY;
        f.seek(HEADER_SIZE + phys * sizeof(Sample), SeekSet);
        if (f.read((uint8_t*)&out[written], sizeof(Sample)) != (int)sizeof(Sample)) break;
        written++;
    }
    f.close();
    return written;
}

uint32_t store_lower_bound(uint32_t ts_min) {
    uint32_t lo = 0, hi = s_count;  // [lo, hi)
    Sample s;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (store_get(mid, s) && s.ts < ts_min) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

void store_checkpoint() {
    if (!mounted) return;
    File f = LittleFS.open(PATH, "r+");
    if (!f) return;
    write_header(f);
    since_ckpt = 0;
    f.close();
}

void store_wipe() {
    if (!mounted) return;
    LittleFS.remove(PATH);
    create_empty();
}
