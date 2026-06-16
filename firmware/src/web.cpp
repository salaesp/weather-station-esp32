// web.cpp — synchronous HTTP server. See web.h.

#include "web.h"
#include "web_page.h"
#include "store.h"
#include "sampler.h"
#include "net.h"
#include <WebServer.h>
#include <time.h>

static WebServer server(80);

// Max points returned per history request (decimated firmware-side).
static const uint32_t MAX_POINTS = 720;
static Sample decimate_buf[MAX_POINTS];  // static: keep it off the heap/stack

// Parse "24h", "7d", "30d", "6h", "all" -> seconds. "all" / unknown handled by
// caller (returns 0 for "all"). Defaults to 24h on a malformed value.
static uint32_t parse_range_seconds(const String& r) {
    if (r == "all") return 0;
    if (r.length() < 2) return 86400;
    char unit = r[r.length() - 1];
    long n = r.substring(0, r.length() - 1).toInt();
    if (n <= 0) return 86400;
    if (unit == 'h') return (uint32_t)n * 3600UL;
    if (unit == 'd') return (uint32_t)n * 86400UL;
    if (unit == 'm') return (uint32_t)n * 60UL;
    return 86400;
}

// Resolve the requested range to a starting logical index and stride.
static void resolve_range(const String& range, uint32_t& start, uint32_t& stride) {
    uint32_t n    = store_count();
    uint32_t secs = parse_range_seconds(range);
    uint32_t now  = (uint32_t)time(nullptr);

    start = 0;
    if (secs != 0 && now > secs) {
        start = store_lower_bound(now - secs);
    }
    uint32_t in_range = (start < n) ? (n - start) : 0;
    stride = (in_range > MAX_POINTS) ? ((in_range + MAX_POINTS - 1) / MAX_POINTS) : 1;
}

static void handle_root() {
    server.send_P(200, "text/html", INDEX_HTML);
}

static void handle_now() {
    char tbuf[16], rbuf[16];
    if (sampler_has_reading()) {
        snprintf(tbuf, sizeof(tbuf), "%.2f", sampler_last_t());
        snprintf(rbuf, sizeof(rbuf), "%.2f", sampler_last_rh());
    } else {
        strcpy(tbuf, "null");
        strcpy(rbuf, "null");
    }
    char buf[224];
    snprintf(buf, sizeof(buf),
        "{\"t\":%s,\"rh\":%s,\"ts\":%lu,\"ip\":\"%s\",\"rssi\":%d,"
        "\"time_valid\":%s,\"count\":%lu}",
        tbuf, rbuf,
        (unsigned long)sampler_last_ts(),
        net_connected() ? net_ip().c_str() : "",
        net_connected() ? net_rssi() : 0,
        net_time_valid() ? "true" : "false",
        (unsigned long)store_count());
    server.send(200, "application/json", buf);
}

static void handle_history() {
    String range = server.hasArg("range") ? server.arg("range") : "24h";
    uint32_t start, stride;
    resolve_range(range, start, stride);
    uint32_t got = store_decimate(start, stride, MAX_POINTS, decimate_buf);

    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "application/json", "");

    String chunk;
    chunk.reserve(1600);
    chunk = "{\"range\":\"" + range + "\",\"stride\":" + String(stride) + ",\"samples\":[";
    for (uint32_t i = 0; i < got; i++) {
        if (i) chunk += ',';
        chunk += '[';
        chunk += String((unsigned long)decimate_buf[i].ts);
        chunk += ',';
        chunk += String(decimate_buf[i].t_centi / 100.0, 2);
        chunk += ',';
        chunk += String(decimate_buf[i].rh_centi / 100.0, 2);
        chunk += ']';
        if (chunk.length() > 1400) { server.sendContent(chunk); chunk = ""; }
    }
    chunk += "]}";
    server.sendContent(chunk);
    server.sendContent("");  // terminate chunked response
}

static void handle_stats() {
    String range = server.hasArg("range") ? server.arg("range") : "24h";
    uint32_t start, stride;
    resolve_range(range, start, stride);
    uint32_t got = store_decimate(start, stride, MAX_POINTS, decimate_buf);

    char buf[256];
    if (got == 0) {
        snprintf(buf, sizeof(buf), "{\"count\":0}");
    } else {
        float tmin = 1e9, tmax = -1e9, tsum = 0;
        float rmin = 1e9, rmax = -1e9, rsum = 0;
        for (uint32_t i = 0; i < got; i++) {
            float t  = decimate_buf[i].t_centi  / 100.0f;
            float rh = decimate_buf[i].rh_centi / 100.0f;
            tmin = min(tmin, t); tmax = max(tmax, t); tsum += t;
            rmin = min(rmin, rh); rmax = max(rmax, rh); rsum += rh;
        }
        snprintf(buf, sizeof(buf),
            "{\"count\":%lu,\"t_min\":%.2f,\"t_avg\":%.2f,\"t_max\":%.2f,"
            "\"rh_min\":%.2f,\"rh_avg\":%.2f,\"rh_max\":%.2f}",
            (unsigned long)got, tmin, tsum / got, tmax, rmin, rsum / got, rmax);
    }
    server.send(200, "application/json", buf);
}

void web_begin() {
    server.on("/", handle_root);
    server.on("/api/now", handle_now);
    server.on("/api/history", handle_history);
    server.on("/api/stats", handle_stats);
    server.onNotFound([]() { server.send(404, "text/plain", "not found"); });
    server.begin();
    Serial.println("web_begin: HTTP server on :80");
}

void web_tick() {
    server.handleClient();
}
