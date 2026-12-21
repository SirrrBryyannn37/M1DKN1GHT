/*
 * M1DKN1GHT Drone Watch v1.8.1 - Real FAA Remote ID (BLE 0xFFFA) + 915M / 2.4G / 5.8G Drone Link Detector
 * Upgrades: Calibrated BLE -dBm RSSI, GPS-stamped CSV logging, Cobalt Blue UI, 1-tap [HUNT] -> RF Geiger!
 */
#include "ui_drone_watch.hpp"

#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace portapack;

namespace ui::external_app::drone_watch {

static constexpr uint8_t kBleCh[3] = {37, 38, 39};
static constexpr int64_t kBleFreq[3] = {2402000000LL, 2426000000LL, 2480000000LL};
static constexpr int64_t kRfFreq[3] = {915000000LL, 2440000000LL, 5800000000LL};

static void fmt_deg(float v, char* out, size_t n) {
    int32_t sc = static_cast<int32_t>(v * 100000.0f + (v >= 0.0f ? 0.5f : -0.5f));
    const char* sgn = (sc < 0) ? "-" : "";
    uint32_t u = (sc < 0) ? static_cast<uint32_t>(-sc) : static_cast<uint32_t>(sc);
    std::snprintf(out, n, "%s%lu.%05lu", sgn,
                  static_cast<unsigned long>(u / 100000u),
                  static_cast<unsigned long>(u % 100000u));
}

static bool parse_opendroneid(const uint8_t* data, uint8_t len, char out_id[17]) {
    size_t i = 0;
    while (i + 1 < len) {
        uint8_t fl = data[i];
        if (fl == 0 || i + 1 + fl > len) break;
        uint8_t ft = data[i + 1];
        const uint8_t* fv = &data[i + 2];
        uint8_t vl = static_cast<uint8_t>(fl - 1);
        // ASTM F3411 OpenDroneID Service Data: AD type 0x16, UUID 0xFFFA (FA FF), AppCode 0x0D
        if (ft == 0x16 && vl >= 4 && fv[0] == 0xFA && fv[1] == 0xFF && fv[2] == 0x0D) {
            std::strncpy(out_id, "FAA-REMOTE-ID", 16);
            out_id[16] = '\0';
            if (vl >= 12 && ((fv[4] >> 4) & 0xF) == 0) {
                size_t k = 0;
                for (size_t j = 6; j < vl && k < 16; ++j) {
                    char c = static_cast<char>(fv[j]);
                    if (c >= 33 && c <= 126) out_id[k++] = c;
                }
                if (k >= 4) out_id[k] = '\0';
            }
            return true;
        }
        i += 1 + fl;
    }
    return false;
}

void DroneCanvasWidget::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{6, 9, 16};
    const ui::Color cobalt{28, 136, 255};
    const ui::Color ice{92, 212, 255};
    const ui::Color bright{236, 244, 255};
    const ui::Color dim{108, 146, 204};
    const ui::Color green{0, 224, 128};
    const ui::Color red{255, 58, 48};
    const ui::Color card{10, 16, 30};
    const ui::Color bar_bg{10, 22, 46};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 2, r.width() - 4, r.height() - 4}, alert_ ? red : cobalt);

    const ui::Color hbg = alert_ ? ui::Color(96, 16, 12) : ui::Color(10, 32, 68);
    painter.fill_rectangle({r.left() + 3, r.top() + 3, r.width() - 6, 18}, hbg);
    painter.draw_string({r.left() + 8, r.top() + 7}, ui::font::fixed_5x8, alert_ ? red : ice, hbg,
                        alert_ ? "!! DRONE SIGNAL DETECTED !!" : "SKY CLEAR - NO DRONES FOUND");

    // Top Box: Real FAA Remote ID Table (y+26..y+122)
    const ui::Rect tbox{r.left() + 6, r.top() + 26, r.width() - 12, 96};
    painter.fill_rectangle(tbox, card);
    painter.draw_rectangle(tbox, rid_mode_ ? ice : ui::Color(24, 62, 136));
    painter.draw_string({tbox.left() + 5, tbox.top() + 4}, ui::font::fixed_5x8, ice, card,
                        "FAA REMOTE ID (BLE 0xFFFA) RX:" + to_string_dec_uint(rx_ble_));

    if (!rid_ || rid_cnt_ == 0) {
        painter.draw_string({tbox.left() + 6, tbox.top() + 24}, ui::font::fixed_5x8, bright, card,
                            rid_mode_ ? "SCANNING FOR DJI / AUTEL / FAA ID..."
                                      : "TAP [RF BANDS]->[REMOTE ID] TO DECODE");
        painter.draw_string({tbox.left() + 6, tbox.top() + 40}, ui::font::fixed_5x8, dim, card,
                            "All US drones >250g broadcast BLE");
        painter.draw_string({tbox.left() + 6, tbox.top() + 52}, ui::font::fixed_5x8, dim, card,
                            "OpenDroneID serials on 2.402-2.480G");
        painter.draw_string({tbox.left() + 6, tbox.top() + 72}, ui::font::fixed_5x8, cobalt, card,
                            has_gps_ ? "DECODED DRONES: 0   GPS:LOCKED" : "DECODED DRONES: 0   GPS:WAIT");
    } else {
        for (size_t i = 0; i < rid_cnt_ && i < 5; ++i) {
            const auto& d = (*rid_)[i];
            const char* dist = (d.rssi >= -58) ? "CLOS" : ((d.rssi >= -76) ? "NEAR" : "FAR ");
            char ln[42];
            std::snprintf(ln, sizeof(ln), "%-13.13s %s %ddB", d.uas_id, dist, static_cast<int>(d.rssi));
            painter.draw_string({tbox.left() + 6, static_cast<ui::Coord>(tbox.top() + 18 + i * 14)},
                                ui::font::fixed_5x8, red, card, ln);
        }
    }

    // Bottom Box: 3-Band Drone RF Link Activity (y+128..y+210)
    const ui::Rect rbox{r.left() + 6, r.top() + 128, r.width() - 12, 82};
    painter.fill_rectangle(rbox, card);
    painter.draw_rectangle(rbox, !rid_mode_ ? ice : ui::Color(24, 62, 136));
    painter.draw_string({rbox.left() + 5, rbox.top() + 5}, ui::font::fixed_5x8, ice, card,
                        "DRONE RF LINK BANDS (0-100%):");

    auto draw_band = [&](int16_t y, const char* name, uint8_t pct) {
        painter.draw_string({rbox.left() + 6, y}, ui::font::fixed_5x8, bright, card, name);
        ui::Rect br{rbox.left() + 86, y, 100, 9};
        painter.fill_rectangle(br, bar_bg);
        int16_t w = static_cast<int16_t>((static_cast<int32_t>(pct) * 98) / 100);
        ui::Color bc = (pct >= 62) ? red : ((pct >= 38) ? ice : cobalt);
        if (w > 0) painter.fill_rectangle({br.left() + 1, br.top() + 1, w, 7}, bc);
        painter.draw_string({rbox.left() + 190, y}, ui::font::fixed_5x8, bc, card,
                            to_string_dec_uint(pct, 3) + "%");
    };
    draw_band(rbox.top() + 22, "915M ELRS/RC", p915_);
    draw_band(rbox.top() + 40, "2.4G DJI/RC ", p24_);
    draw_band(rbox.top() + 58, "5.8G FPV/VID", p58_);

    painter.draw_string({r.left() + 8, r.top() + 218}, ui::font::fixed_5x8, ice, bg, msg_);
    painter.draw_string({r.left() + 8, r.top() + 234}, ui::font::fixed_5x8, logging_ ? green : dim, bg,
                        logging_ ? "LOGGING +GPS -> /LOGS/DRONE_WATCH.CSV"
                                 : "[SAFE] PASSIVE | TAP [HUNT] -> GEIGER");
}

DroneWatchView::DroneWatchView(ui::NavigationView& nav)
    : nav_{nav} {
    add_children({&canvas, &btn_mode, &btn_hunt, &btn_log, &btn_clr});
    btn_mode.on_select = [this](ui::Button&) {
        if (rid_mode_) start_rf_mode();
        else start_rid_mode();
    };
    btn_hunt.on_select = [this](ui::Button&) { handoff_geiger(); };
    btn_log.on_select = [this](ui::Button&) {
        logging_ = !logging_;
        btn_log.set_text(logging_ ? "SAV*" : "SAVE");
        msg_ = logging_ ? "LOGGING -> /LOGS/DRONE_WATCH.CSV" : "LOGGING STOPPED";
        refresh();
    };
    btn_clr.on_select = [this](ui::Button&) {
        rid_.fill(RemoteIdHit{}); rid_cnt_ = 0; p915_ = p24_ = p58_ = 0;
        alert_ = false; rx_ble_ = 0; msg_ = "CLEARED"; refresh();
    };
    load_home_gps();
    start_rid_mode();
}

DroneWatchView::~DroneWatchView() {
    receiver_model.disable();
    baseband::shutdown();
}

void DroneWatchView::focus() { btn_mode.focus(); }

void DroneWatchView::load_home_gps() {
    File f{};
    if (!f.open(u"GPS/HOME.TXT").is_valid()) {
        char buf[64]{};
        auto res = f.read(buf, sizeof(buf) - 1);
        if (res.is_ok() && res.value() > 3) {
            buf[res.value()] = '\0';
            char* comma = std::strchr(buf, ',');
            if (comma) {
                *comma = '\0';
                float la = std::strtof(buf, nullptr);
                float lo = std::strtof(comma + 1, nullptr);
                if (la != 0.0f || lo != 0.0f) {
                    my_lat_ = la; my_lon_ = lo; has_home_gps_ = true;
                }
            }
        }
    }
}

void DroneWatchView::on_gps(const GPSPosDataMessage& msg) {
    if (msg.lat == 0.0f && msg.lon == 0.0f) return;
    if (msg.lat < -90.0f || msg.lat > 90.0f || msg.lon < -180.0f || msg.lon > 180.0f) return;
    my_lat_ = msg.lat;
    my_lon_ = msg.lon;
    has_live_gps_ = true;
}

void DroneWatchView::handoff_geiger() {
    ensure_directory(u"SETTINGS");
    File f{};
    if (!f.create(u"SETTINGS/GEIGER.TGT").is_valid()) {
        char line[72];
        if (rid_cnt_ > 0 && rid_[0].used) {
            const auto& d = rid_[0];
            std::snprintf(line, sizeof(line), "BLE,%02X:%02X:%02X:%02X:%02X:%02X,DRONE %.10s\r\n",
                          d.mac[0], d.mac[1], d.mac[2], d.mac[3], d.mac[4], d.mac[5], d.uas_id);
        } else {
            int64_t fhz = kRfFreq[2];
            const char* lbl = "5.8G DRONE FPV";
            if (p915_ >= p24_ && p915_ >= p58_ && p915_ > 0) {
                fhz = kRfFreq[0]; lbl = "915M DRONE RC";
            } else if (p24_ >= p58_ && p24_ > 0) {
                fhz = kRfFreq[1]; lbl = "2.4G DRONE LINK";
            }
            std::snprintf(line, sizeof(line), "RF,%lld,%s\r\n", static_cast<long long>(fhz), lbl);
        }
        f.write(line, std::strlen(line));
    }
    msg_ = "LOCKING DRONE IN RF GEIGER...";
    refresh();
    ui::request_deferred_app_launch("rf_geiger");
}

void DroneWatchView::start_rid_mode() {
    rid_mode_ = true;
    btn_mode.set_text("REMOTE ID");
    msg_ = "DECODING FAA REMOTE ID (BLE 37/38/39)";
    receiver_model.disable();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_btle_rx);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_target_frequency(kBleFreq[ble_idx_]);
    receiver_model.enable();
    baseband::set_btlerx(kBleCh[ble_idx_]);
    refresh();
}

void DroneWatchView::start_rf_mode() {
    rid_mode_ = false;
    btn_mode.set_text("RF BANDS");
    msg_ = "SWEEPING 915M / 2.4G / 5.8G DRONE RF";
    settle_ = 0;
    receiver_model.disable();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(15000000);
    receiver_model.set_baseband_bandwidth(20000000);
    receiver_model.set_target_frequency(kRfFreq[rf_idx_]);
    receiver_model.enable();
    refresh();
}

void DroneWatchView::on_ble(const BlePacketData* pkt) {
    if (!rid_mode_ || !pkt) return;
    rx_ble_++;
    char uid[17]{};
    if (!parse_opendroneid(pkt->data, pkt->dataLen, uid)) {
        if ((rx_ble_ % 20) == 0) refresh();
        return;
    }
    // Calibrated HackRF proc_btlerx max_dB (-28..+13) -> real -dBm (-90..-49)
    const int16_t cal_db = static_cast<int16_t>(
        std::max<int>(-98, std::min<int>(-28, static_cast<int>(pkt->max_dB) - 62)));
    alert_ = true;
    for (size_t i = 0; i < rid_cnt_; ++i) {
        if (std::memcmp(rid_[i].mac, pkt->macAddress, 6) == 0) {
            rid_[i].rssi = static_cast<int16_t>((rid_[i].rssi * 3 + cal_db) / 4);
            if (rid_[i].hits < 9999) rid_[i].hits++;
            refresh();
            return;
        }
    }
    size_t slot = (rid_cnt_ < 6) ? rid_cnt_++ : 0;
    RemoteIdHit h{};
    h.used = true;
    std::memcpy(h.mac, pkt->macAddress, 6);
    std::strncpy(h.uas_id, uid, 16);
    h.rssi = cal_db;
    h.hits = 1;
    rid_[slot] = h;
    msg_ = "FAA REMOTE ID DRONE LOGGED!";
    if (logging_) {
        ensure_directory(u"LOGS");
        File f{};
        if (!f.append(u"LOGS/DRONE_WATCH.CSV").is_valid()) {
            char lat_s[16] = "0", lon_s[16] = "0";
            const bool hg = has_live_gps_ || has_home_gps_;
            if (hg) { fmt_deg(my_lat_, lat_s, sizeof(lat_s)); fmt_deg(my_lon_, lon_s, sizeof(lon_s)); }
            char ln[112];
            std::snprintf(ln, sizeof(ln), "%s,%02X:%02X:%02X:%02X:%02X:%02X,%d,%s,%s,%s\r\n",
                          uid, h.mac[0], h.mac[1], h.mac[2], h.mac[3], h.mac[4], h.mac[5],
                          static_cast<int>(h.rssi), lat_s, lon_s,
                          has_live_gps_ ? "LIVE" : (has_home_gps_ ? "HOME" : "NONE"));
            f.write(ln, std::strlen(ln));
        }
    }
    refresh();
}

void DroneWatchView::on_rssi(const RSSIStatistics& st) {
    if (rid_mode_) return;
    if (settle_ < 2) { settle_++; return; }
    uint8_t pct = static_cast<uint8_t>((static_cast<uint16_t>(st.max) * 100u) / 255u);
    if (rf_idx_ == 0) p915_ = pct;
    else if (rf_idx_ == 1) p24_ = pct;
    else p58_ = pct;
    if (p915_ >= 65 || p58_ >= 62 || rid_cnt_ > 0) alert_ = true;
    else if (rid_cnt_ == 0 && p915_ < 45 && p58_ < 45) alert_ = false;
    rf_idx_ = (rf_idx_ + 1) % 3;
    settle_ = 0;
    receiver_model.set_target_frequency(kRfFreq[rf_idx_]);
    refresh();
}

void DroneWatchView::on_tick() {
    if (!rid_mode_) return;
    if (++ticks_ >= 45) {
        ticks_ = 0;
        ble_idx_ = (ble_idx_ + 1) % 3;
        receiver_model.set_target_frequency(kBleFreq[ble_idx_]);
        baseband::set_btlerx(kBleCh[ble_idx_]);
        refresh();
    }
}

void DroneWatchView::refresh() {
    canvas.set_state(rid_mode_, &rid_, rid_cnt_, p915_, p24_, p58_, rx_ble_, alert_, logging_,
                     has_live_gps_ || has_home_gps_, msg_);
}

}  // namespace ui::external_app::drone_watch
