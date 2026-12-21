/*
 * M1DKN1GHT Tail & Tracker Guard v1.8 - Anti-Tail BLE + Car TPMS Follower Detector
 * Fixes: Zero-crash deferred Geiger handoff with exact MAC/Freq lock, calibrated BLE -dBm,
 * persistent [MINE] own-device whitelist, and GPS-free [LEG+] multi-stop tail detection!
 */
#include "ui_convoy_watch.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace portapack;

namespace ui::external_app::convoy_watch {

static uint8_t popcount16(uint16_t x) {
    uint8_t c = 0;
    while (x) {
        c += static_cast<uint8_t>(x & 1u);
        x >>= 1;
    }
    return c;
}

static uint32_t approx_dist_m(float lat1, float lon1, float lat2, float lon2) {
    const float dlat = (lat2 - lat1) * 111320.0f;
    const float cos_lat = std::cos(lat1 * 0.01745329f);
    const float dlon = (lon2 - lon1) * 111320.0f * cos_lat;
    const float d = std::sqrt(dlat * dlat + dlon * dlon);
    return (d < 0.0f) ? 0u : static_cast<uint32_t>(d + 0.5f);
}

static const char* prox_label(int16_t dbm) {
    if (dbm >= -55) return "<3ft HERE!";
    if (dbm >= -65) return "SAME ROOM";
    if (dbm >= -78) return "NEARBY";
    return "FAR";
}

static bool is_tracker_tag(const char* tag) {
    return (std::strcmp(tag, "AIRTAG") == 0 ||
            std::strcmp(tag, "TILE!") == 0 ||
            std::strcmp(tag, "SMTAG") == 0 ||
            std::strcmp(tag, "G-TAG!") == 0 ||
            std::strcmp(tag, "FLIPPR") == 0);
}

static void fmt_deg(float v, char* out, size_t n, int dec) {
    float s = (dec == 5) ? 100000.0f : 1000.0f;
    int32_t sc = static_cast<int32_t>(v * s + (v >= 0.0f ? 0.5f : -0.5f));
    const char* sgn = (sc < 0) ? "-" : "";
    uint32_t u = (sc < 0) ? static_cast<uint32_t>(-sc) : static_cast<uint32_t>(sc);
    if (dec == 5) {
        std::snprintf(out, n, "%s%lu.%05lu", sgn,
                      static_cast<unsigned long>(u / 100000u),
                      static_cast<unsigned long>(u % 100000u));
    } else {
        std::snprintf(out, n, "%s%lu.%03lu", sgn,
                      static_cast<unsigned long>(u / 1000u),
                      static_cast<unsigned long>(u % 1000u));
    }
}

void ConvoyCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{6, 9, 16};
    const ui::Color cobalt{28, 136, 255};
    const ui::Color ice{92, 212, 255};
    const ui::Color navy{10, 24, 54};
    const ui::Color border{24, 62, 136};
    const ui::Color green{0, 232, 136};
    const ui::Color red{255, 52, 64};
    const ui::Color mag{255, 64, 144};
    const ui::Color bright{236, 244, 255};
    const ui::Color dim{112, 148, 204};
    const ui::Font& f5 = ui::font::fixed_5x8;

    const bool alert = (followers_ > 0);
    const ui::Color frame = alert ? red : cobalt;
    const ui::Color hbg = alert ? ui::Color(92, 14, 18) : navy;

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 2, r.width() - 4, r.height() - 4}, frame);
    painter.fill_rectangle({r.left() + 3, r.top() + 3, r.width() - 6, 17}, hbg);

    char hdr[48];
    if (alert) {
        std::snprintf(hdr, sizeof(hdr), "!! TAIL ALERT: %u FOLLOWING YOU !!", static_cast<unsigned>(followers_));
    } else {
        std::snprintf(hdr, sizeof(hdr), "TAIL GUARD [%s] LEG:%u SEEN:%u",
                      active_tpms_ ? "TIRES" : "BLE  ",
                      static_cast<unsigned>(cur_leg_),
                      static_cast<unsigned>(cnt_));
    }
    painter.draw_string({r.left() + 7, r.top() + 7}, f5, alert ? red : ice, hbg, hdr);

    // Table Header (y=23..35)
    painter.fill_rectangle({r.left() + 4, r.top() + 23, r.width() - 8, 12}, ui::Color(10, 16, 30));
    painter.draw_string({r.left() + 7, r.top() + 25}, f5, dim, ui::Color(10, 16, 30),
                        "DEVICE ID    LEGS  DIST  STATUS");

    // Up to 7 Tracked Rows (y=38..150)
    if (!items_ || cnt_ == 0) {
        painter.draw_string({r.left() + 10, r.top() + 54}, f5, ice, bg,
                            "WATCHING FOR TAILS & TRACKERS...");
        painter.draw_string({r.left() + 10, r.top() + 72}, f5, bright, bg,
                            "1. Tap [MINE] on YOUR own devices");
        painter.draw_string({r.left() + 10, r.top() + 88}, f5, bright, bg,
                            "2. Tap [LEG+] at each stop/turn");
        painter.draw_string({r.left() + 10, r.top() + 104}, f5, green, bg,
                            "3. Seen at 2+ legs/150m = TAIL!");
        painter.draw_string({r.left() + 10, r.top() + 120}, f5, ice, bg,
                            "4. Tap [HUNT] -> RF Geiger Lock!");
    } else {
        size_t start = (sel_ >= 7) ? (sel_ - 6) : 0;
        size_t row_i = 0;
        for (size_t i = start; i < MAX_TRACKED && row_i < 7; ++i) {
            const auto& e = (*items_)[i];
            if (!e.used) continue;
            const ui::Coord y = static_cast<ui::Coord>(r.top() + 38 + row_i * 16);
            const bool is_sel = (i == sel_);
            const bool flw = (!e.is_mine && e.risk >= 65);
            const bool is_trkr = (!e.is_mine && is_tracker_tag(e.tag));
            const ui::Color rbg = is_sel ? ui::Color(14, 34, 74) : bg;
            painter.fill_rectangle({r.left() + 4, y, r.width() - 8, 15}, rbg);

            char short_id[8];
            if (e.is_tpms) {
                std::snprintf(short_id, sizeof(short_id), "%02X%02X", e.id[2], e.id[3]);
            } else {
                std::snprintf(short_id, sizeof(short_id), "%02X:%02X", e.id[4], e.id[5]);
            }
            const uint8_t legs = popcount16(e.leg_mask);
            const char* st = e.is_mine ? "MINE "
                                       : (flw ? "TAIL!" : ((e.risk >= 35) ? "WATCH" : "OK   "));
            char line[48];
            std::snprintf(line, sizeof(line), "%-6.6s %-5.5s %uLG %4lum %-5s",
                          e.tag, short_id,
                          static_cast<unsigned>(legs),
                          static_cast<unsigned long>(e.moved_m > 9999 ? 9999 : e.moved_m),
                          st);
            ui::Color tc = e.is_mine ? dim
                                     : (flw ? red : (is_trkr ? mag : (is_sel ? ice : bright)));
            painter.draw_string({r.left() + 7, y + 3}, f5, tc, rbg, line);
            row_i++;
        }
    }

    // Selected Entity Dossier Card (y=154..218)
    const ui::Rect card{r.left() + 6, r.top() + 154, r.width() - 12, 64};
    painter.fill_rectangle(card, navy);
    painter.draw_rectangle(card, alert ? red : border);

    if (items_ && sel_ < MAX_TRACKED && (*items_)[sel_].used) {
        const auto& e = (*items_)[sel_];
        char l1[44], l2[44], l3[44], l4[44];
        if (e.is_tpms) {
            std::snprintf(l1, sizeof(l1), "CAR TIRE ID: %02X%02X%02X%02X (TPMS)",
                          e.id[0], e.id[1], e.id[2], e.id[3]);
        } else {
            std::snprintf(l1, sizeof(l1), "%-6s %02X:%02X:%02X:%02X:%02X:%02X",
                          e.tag, e.id[0], e.id[1], e.id[2], e.id[3], e.id[4], e.id[5]);
        }
        const uint16_t span = (e.last_s >= e.first_s) ? static_cast<uint16_t>(e.last_s - e.first_s) : 0;
        const uint8_t legs = popcount16(e.leg_mask);
        std::snprintf(l2, sizeof(l2), "%ux | %ddBm (%s) | %us",
                      static_cast<unsigned>(e.hits), static_cast<int>(e.last_db),
                      e.is_tpms ? "CAR TIRE" : prox_label(e.last_db), static_cast<unsigned>(span));
        std::snprintf(l3, sizeof(l3), "SPOTS:%u LEG(S) | MOVED:%lum",
                      static_cast<unsigned>(legs), static_cast<unsigned long>(e.moved_m));
        const char* verdict = e.is_mine
                                  ? "IGNORED (YOUR DEVICE - TAP [MINE])"
                                  : ((e.risk >= 65) ? "!! TAILING YOU! TAP [HUNT] NOW !!"
                                                    : ((e.risk >= 35) ? "WATCH: STILL NEAR - TAP [LEG+]"
                                                                      : "OK: PASSERBY | [MINE]=IGNORE OWN"));
        std::snprintf(l4, sizeof(l4), "%.36s", verdict);
        painter.draw_string({card.left() + 5, card.top() + 4}, f5, ice, navy, l1);
        painter.draw_string({card.left() + 5, card.top() + 18}, f5, bright, navy, l2);
        painter.draw_string({card.left() + 5, card.top() + 32}, f5, (!e.is_mine && (legs >= 2 || e.moved_m >= 150)) ? red : ice, navy, l3);
        painter.draw_string({card.left() + 5, card.top() + 47}, f5, e.is_mine ? dim : ((e.risk >= 65) ? red : green), navy, l4);
    } else {
        painter.draw_string({card.left() + 6, card.top() + 8}, f5, ice, navy, "WORKS WITH OR WITHOUT GPS:");
        painter.draw_string({card.left() + 6, card.top() + 24}, f5, bright, navy, "[MINE]=Ignore your phone/AirTag/car");
        painter.draw_string({card.left() + 6, card.top() + 40}, f5, green, navy, "[LEG+]=New stop -> 2+ legs = TAIL!");
    }

    // GPS + Guided Footer (y=224..250)
    char gline[48];
    if (has_gps_) {
        char la[12]{}, lo[12]{};
        fmt_deg(lat_, la, sizeof(la), 3);
        fmt_deg(lon_, lo, sizeof(lo), 3);
        std::snprintf(gline, sizeof(gline), "%s:%s,%s | MODE:%s",
                      live_gps_ ? "GPS" : "HOM", la, lo,
                      (mode_ == ConvoyMode::AUTO_DUAL) ? "BLE+CAR"
                                                       : ((mode_ == ConvoyMode::BLE_ONLY) ? "BLE" : "TIRES"));
    } else {
        std::snprintf(gline, sizeof(gline), "NO GPS: USE [LEG+] AT EACH TURN!");
    }
    painter.draw_string({r.left() + 8, r.top() + 225}, f5, has_gps_ ? green : dim, bg, gline);
    char sbuf[44];
    std::snprintf(sbuf, sizeof(sbuf), "%.37s", status_);
    painter.draw_string({r.left() + 8, r.top() + 239}, f5, alert ? red : ice, bg, sbuf);
}

ConvoyWatchView::ConvoyWatchView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_mode, &btn_leg, &btn_mine, &btn_geiger, &btn_log});

    btn_mode.on_select = [this](ui::Button&) {
        mode_ = static_cast<ConvoyMode>((static_cast<uint8_t>(mode_) + 1u) % 3u);
        if (mode_ == ConvoyMode::AUTO_DUAL) {
            btn_mode.set_text("DUAL");
            status_str_ = "AUTO: BLE TRACKERS + CAR TIRES";
        } else if (mode_ == ConvoyMode::BLE_ONLY) {
            btn_mode.set_text("BLE");
            enter_sensor(false);
            status_str_ = "BLE ONLY: AIRTAGS / PHONES / TAGS";
        } else {
            btn_mode.set_text("TPMS");
            enter_sensor(true);
            status_str_ = "CAR TIRES ONLY (315/433M TPMS)";
        }
        refresh();
    };
    btn_leg.on_select = [this](ui::Button&) { advance_leg("MANUAL"); };
    btn_mine.on_select = [this](ui::Button&) { toggle_mine(); };
    btn_geiger.on_select = [this](ui::Button&) { handoff_geiger(); };
    btn_log.on_select = [this](ui::Button&) { export_all_csv(); };

    load_home_gps();
    load_whitelist();
    sig_tick_ = rtc_time::signal_tick_second += [this]() { on_tick_second(); };
    enter_sensor(false);
}

ConvoyWatchView::~ConvoyWatchView() {
    rtc_time::signal_tick_second -= sig_tick_;
    receiver_model.disable();
    baseband::shutdown();
}

void ConvoyWatchView::focus() { btn_mode.focus(); }

bool ConvoyWatchView::on_encoder(const ui::EncoderEvent delta) {
    if (cnt_ == 0) return false;
    for (size_t step = 0; step < MAX_TRACKED; ++step) {
        if (delta > 0) sel_ = (sel_ + 1) % MAX_TRACKED;
        else sel_ = (sel_ == 0) ? (MAX_TRACKED - 1) : (sel_ - 1);
        if (items_[sel_].used) break;
    }
    refresh();
    return true;
}

void ConvoyWatchView::load_home_gps() {
    File f{};
    if (!f.open(u"GPS/HOME.TXT").is_valid()) {
        char buf[64]{};
        auto res = f.read(buf, sizeof(buf) - 1);
        if (res.is_ok() && res.value() > 3) {
            buf[res.value()] = '\0';
            char* comma = nullptr;
            for (size_t i = 0; buf[i]; ++i) {
                if (buf[i] == ',') { comma = &buf[i]; break; }
            }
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

void ConvoyWatchView::load_whitelist() {
    File f{};
    if (f.open(u"SETTINGS/MY_SAFE.TXT").is_valid()) return;
    char buf[512]{};
    auto res = f.read(buf, sizeof(buf) - 1);
    if (!res.is_ok() || res.value() == 0) return;
    buf[res.value()] = '\0';

    size_t idx = 0;
    const char* p = buf;
    while (*p && idx < MAX_WHITELIST) {
        while (*p == '\r' || *p == '\n' || *p == ' ') ++p;
        if (!*p) break;
        bool is_t = (*p == 'T');
        if ((*p == 'B' || *p == 'T') && p[1] == ':') {
            p += 2;
            uint8_t bytes[6]{};
            int need = is_t ? 4 : 6;
            bool ok = true;
            for (int k = 0; k < need; ++k) {
                char hex[3] = {p[0], p[1], '\0'};
                if (!p[0] || !p[1]) { ok = false; break; }
                bytes[k] = static_cast<uint8_t>(std::strtoul(hex, nullptr, 16));
                p += 2;
                if (*p == ':') ++p;
            }
            if (ok) {
                safe_ids_[idx].used = true;
                safe_ids_[idx].is_tpms = is_t;
                std::memcpy(safe_ids_[idx].id, bytes, 6);
                idx++;
            }
        }
        while (*p && *p != '\n') ++p;
    }
}

void ConvoyWatchView::save_whitelist() {
    ensure_directory(u"SETTINGS");
    File f{};
    if (f.create(u"SETTINGS/MY_SAFE.TXT").is_valid()) return;
    for (const auto& s : safe_ids_) {
        if (!s.used) continue;
        char row[28];
        if (s.is_tpms) {
            std::snprintf(row, sizeof(row), "T:%02X%02X%02X%02X\r\n",
                          s.id[0], s.id[1], s.id[2], s.id[3]);
        } else {
            std::snprintf(row, sizeof(row), "B:%02X:%02X:%02X:%02X:%02X:%02X\r\n",
                          s.id[0], s.id[1], s.id[2], s.id[3], s.id[4], s.id[5]);
        }
        f.write(row, std::strlen(row));
    }
}

bool ConvoyWatchView::is_whitelisted(bool is_tpms, const uint8_t* id) const {
    const size_t n = is_tpms ? 4u : 6u;
    for (const auto& s : safe_ids_) {
        if (s.used && s.is_tpms == is_tpms && std::memcmp(s.id, id, n) == 0) return true;
    }
    return false;
}

void ConvoyWatchView::toggle_mine() {
    if (cnt_ == 0 || sel_ >= MAX_TRACKED || !items_[sel_].used) {
        status_str_ = "SPIN WHEEL TO PICK A DEVICE FIRST";
        refresh();
        return;
    }
    auto& e = items_[sel_];
    const size_t n = e.is_tpms ? 4u : 6u;
    if (e.is_mine) {
        for (auto& s : safe_ids_) {
            if (s.used && s.is_tpms == e.is_tpms && std::memcmp(s.id, e.id, n) == 0) {
                s = SafeId{};
            }
        }
        e.is_mine = false;
        status_str_ = "REMOVED FROM MY DEVICES";
    } else {
        SafeId* slot = nullptr;
        for (auto& s : safe_ids_) {
            if (!s.used) { slot = &s; break; }
        }
        if (!slot) slot = &safe_ids_[0];
        slot->used = true;
        slot->is_tpms = e.is_tpms;
        std::memcpy(slot->id, e.id, 6);
        e.is_mine = true;
        status_str_ = "MARKED [MINE] -> SAVED & IGNORED";
    }
    save_whitelist();
    update_entity_metrics(e);
    recount_followers();
    refresh();
}

void ConvoyWatchView::advance_leg(const char* why) {
    if (cur_leg_ < 15) cur_leg_++;
    else cur_leg_ = 1;
    char msg[44];
    std::snprintf(msg, sizeof(msg), "SPOT/LEG %u (%s) - WATCHING TAILS!",
                  static_cast<unsigned>(cur_leg_), why);
    status_str_ = msg;
    refresh();
}

void ConvoyWatchView::handoff_geiger() {
    ensure_directory(u"SETTINGS");
    File f{};
    if (!f.create(u"SETTINGS/GEIGER.TGT").is_valid()) {
        char line[64];
        if (cnt_ > 0 && sel_ < MAX_TRACKED && items_[sel_].used) {
            const auto& e = items_[sel_];
            if (e.is_tpms) {
                std::snprintf(line, sizeof(line), "RF,%lld,CAR TPMS %02X%02X\r\n",
                              static_cast<long long>(tpms_433_ ? 433920000LL : 315000000LL),
                              e.id[2], e.id[3]);
            } else {
                std::snprintf(line, sizeof(line), "BLE,%02X:%02X:%02X:%02X:%02X:%02X,%s\r\n",
                              e.id[0], e.id[1], e.id[2], e.id[3], e.id[4], e.id[5], e.tag);
            }
        } else {
            std::snprintf(line, sizeof(line), "RF,433920000,BUG / TRACKER\r\n");
        }
        f.write(line, std::strlen(line));
    }
    status_str_ = "LOCKING TARGET IN RF GEIGER...";
    refresh();
    // SAFE deferred launch — NEVER call nav_.launch_external_app() from inside an external app!
    ui::request_deferred_app_launch("rf_geiger");
}

void ConvoyWatchView::enter_sensor(bool tpms) {
    receiver_model.disable();
    baseband::shutdown();
    active_tpms_ = tpms;
    cycle_sec_ = 0;

    if (!tpms) {
        baseband::run_image(portapack::spi_flash::image_tag_btle_rx);
        receiver_model.set_modulation(ReceiverModel::Mode::WidebandFMAudio);
        receiver_model.set_sampling_rate(4000000);
        receiver_model.set_baseband_bandwidth(4000000);
        receiver_model.set_lna(32);
        receiver_model.set_vga(32);
        receiver_model.set_rf_amp(false);
        ble_ch_ = 37;
        receiver_model.set_target_frequency(2402000000LL);
        receiver_model.enable();
        baseband::set_btlerx(37);
    } else {
        baseband::run_image(portapack::spi_flash::image_tag_tpms);
        receiver_model.set_sampling_rate(2457600);
        receiver_model.set_baseband_bandwidth(1750000);
        receiver_model.set_lna(32);
        receiver_model.set_vga(32);
        receiver_model.set_rf_amp(false);
        receiver_model.set_target_frequency(tpms_433_ ? 433920000LL : 315000000LL);
        receiver_model.enable();
    }
    refresh();
}

void ConvoyWatchView::update_entity_metrics(TrackedEntity& e) {
    e.leg_mask |= static_cast<uint16_t>(1u << ((cur_leg_ - 1u) & 15u));

    if (has_live_gps_ || has_home_gps_) {
        if (!e.has_first_gps) {
            e.has_first_gps = true;
            e.first_lat = my_lat_;
            e.first_lon = my_lon_;
        }
        e.last_lat = my_lat_;
        e.last_lon = my_lon_;
        uint32_t d = approx_dist_m(e.first_lat, e.first_lon, e.last_lat, e.last_lon);
        if (d > e.moved_m) e.moved_m = d;
    }

    if (e.is_mine) {
        e.risk = 0;
        return;
    }

    const uint16_t span = (e.last_s >= e.first_s) ? static_cast<uint16_t>(e.last_s - e.first_s) : 0;
    const uint8_t legs = popcount16(e.leg_mask);
    uint32_t score = 0;

    // 1. Multi-location checkpoint match (works even with ZERO GPS!)
    if (legs >= 2) score += 65u + std::min<uint32_t>(30u, static_cast<uint32_t>(legs - 2) * 15u);
    // 2. GPS distance followed
    if (e.moved_m >= 150) score += 65u + std::min<uint32_t>(30u, (e.moved_m - 150u) / 20u);
    else if (e.moved_m >= 60) score += 35u;
    // 3. Sustained dwell persistence
    if (span >= 120 && e.hits >= 5) score += 45u;
    else if (span >= 45 && e.hits >= 4) score += 20u;
    // 4. Dedicated tracking tag signature (AirTag / Tile / SmartTag / Google FindMy)
    if (is_tracker_tag(e.tag)) score += 25u;
    if (score > 99) score = 99;
    e.risk = static_cast<uint8_t>(score);

    if (e.risk >= 65 && !e.logged_alert) {
        e.logged_alert = true;
        log_entity_csv(e, "TAIL_ALERT");
        status_str_ = "!! TAIL ALERT LOGGED -> TAP [HUNT] !!";
    }
}

void ConvoyWatchView::recount_followers() {
    uint8_t f = 0;
    for (const auto& e : items_) {
        if (e.used && !e.is_mine && e.risk >= 65) f++;
    }
    followers_ = f;
}

void ConvoyWatchView::log_entity_csv(const TrackedEntity& e, const char* reason) {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/CONVOY_TAIL.CSV").is_valid()) {
        char idbuf[24];
        if (e.is_tpms) {
            std::snprintf(idbuf, sizeof(idbuf), "TPMS_%02X%02X%02X%02X", e.id[0], e.id[1], e.id[2], e.id[3]);
        } else {
            std::snprintf(idbuf, sizeof(idbuf), "%02X:%02X:%02X:%02X:%02X:%02X",
                          e.id[0], e.id[1], e.id[2], e.id[3], e.id[4], e.id[5]);
        }
        char fla[16] = "0", flo[16] = "0", lla[16] = "0", llo[16] = "0";
        if (e.has_first_gps) {
            fmt_deg(e.first_lat, fla, sizeof(fla), 5);
            fmt_deg(e.first_lon, flo, sizeof(flo), 5);
            fmt_deg(e.last_lat, lla, sizeof(lla), 5);
            fmt_deg(e.last_lon, llo, sizeof(llo), 5);
        }
        char row[192];
        std::snprintf(row, sizeof(row), "%s,%s,%s,%u,%lu,%u,%u,%s,%s,%s,%s\r\n",
                      reason, e.is_tpms ? "TPMS" : "BLE", idbuf,
                      static_cast<unsigned>(e.hits), static_cast<unsigned long>(e.moved_m),
                      static_cast<unsigned>(e.risk), static_cast<unsigned>(popcount16(e.leg_mask)),
                      fla, flo, lla, llo);
        f.write(row, std::strlen(row));
    }
}

void ConvoyWatchView::export_all_csv() {
    size_t saved = 0;
    for (const auto& e : items_) {
        if (e.used && !e.is_mine) {
            log_entity_csv(e, e.risk >= 65 ? "FOLLOWER" : "SNAPSHOT");
            saved++;
        }
    }
    char m[48];
    std::snprintf(m, sizeof(m), "SAVED %u -> /LOGS/CONVOY_TAIL.CSV", static_cast<unsigned>(saved));
    status_str_ = m;
    refresh();
}

void ConvoyWatchView::on_ble(const BlePacketData* pkt) {
    if (!pkt || active_tpms_) return;
    TrackedEntity* slot = nullptr;
    TrackedEntity* empty = nullptr;
    TrackedEntity* oldest = &items_[0];
    for (auto& e : items_) {
        if (e.used && !e.is_tpms && std::memcmp(e.id, pkt->macAddress, 6) == 0) { slot = &e; break; }
        if (!e.used && !empty) empty = &e;
        if (e.used && e.risk < 65 && e.last_s < oldest->last_s) oldest = &e;
    }
    if (!slot) {
        slot = empty ? empty : oldest;
        if (!slot->used) cnt_++;
        *slot = TrackedEntity{};
        slot->used = true;
        slot->is_tpms = false;
        std::memcpy(slot->id, pkt->macAddress, 6);
        slot->is_mine = is_whitelisted(false, slot->id);
        std::snprintf(slot->tag, sizeof(slot->tag), "BLE");
        slot->first_s = uptime_s_;
    }
    for (uint8_t i = 0; i + 3 < pkt->dataLen;) {
        uint8_t fl = pkt->data[i];
        if (fl == 0 || i + fl >= pkt->dataLen) break;
        uint8_t ft = pkt->data[i + 1];
        if (ft == 0xFF && fl >= 5 && pkt->data[i + 2] == 0x4C && pkt->data[i + 3] == 0x00) {
            uint8_t sub = pkt->data[i + 4];
            std::snprintf(slot->tag, sizeof(slot->tag), (sub == 0x12 || sub == 0x19) ? "AIRTAG" : "APPLE");
        } else if (ft == 0xFF && fl >= 4 && pkt->data[i + 2] == 0x75 && pkt->data[i + 3] == 0x00) {
            std::snprintf(slot->tag, sizeof(slot->tag), "SAMSNG");
        } else if ((ft == 0x02 || ft == 0x03 || ft == 0x16) && fl >= 3) {
            uint16_t u16 = static_cast<uint16_t>(pkt->data[i + 2] | (pkt->data[i + 3] << 8));
            if (u16 == 0xFEED || u16 == 0xFEEC) std::snprintf(slot->tag, sizeof(slot->tag), "TILE!");
            else if (u16 == 0xFD5A) std::snprintf(slot->tag, sizeof(slot->tag), "SMTAG");
            else if (u16 == 0xFE2C || u16 == 0xFD44 || u16 == 0xFEAA) std::snprintf(slot->tag, sizeof(slot->tag), "G-TAG!");
            else if (u16 == 0x3081 || u16 == 0x3082) std::snprintf(slot->tag, sizeof(slot->tag), "FLIPPR");
        }
        i = static_cast<uint8_t>(i + fl + 1);
    }
    int16_t cal_dbm = static_cast<int16_t>(
        std::max<int>(-98, std::min<int>(-28, static_cast<int>(pkt->max_dB) - 62)));
    slot->last_db = (slot->hits == 0) ? cal_dbm : static_cast<int16_t>((slot->last_db * 3 + cal_dbm) / 4);
    slot->hits++;
    slot->last_s = uptime_s_;
    update_entity_metrics(*slot);
    recount_followers();
    if (!items_[sel_].used) sel_ = static_cast<size_t>(slot - items_.data());
    refresh();
}

void ConvoyWatchView::on_tpms(const tpms::Packet& pkt) {
    if (!active_tpms_) return;
    auto ro = pkt.reading();
    if (!ro.is_valid()) return;
    const uint32_t sid = ro.value().id().value();
    uint8_t id4[4] = {
        static_cast<uint8_t>((sid >> 24) & 0xFFu),
        static_cast<uint8_t>((sid >> 16) & 0xFFu),
        static_cast<uint8_t>((sid >> 8) & 0xFFu),
        static_cast<uint8_t>(sid & 0xFFu),
    };

    TrackedEntity* slot = nullptr;
    TrackedEntity* empty = nullptr;
    TrackedEntity* oldest = &items_[0];
    for (auto& e : items_) {
        if (e.used && e.is_tpms && std::memcmp(e.id, id4, 4) == 0) { slot = &e; break; }
        if (!e.used && !empty) empty = &e;
        if (e.used && e.risk < 65 && e.last_s < oldest->last_s) oldest = &e;
    }
    if (!slot) {
        slot = empty ? empty : oldest;
        if (!slot->used) cnt_++;
        *slot = TrackedEntity{};
        slot->used = true;
        slot->is_tpms = true;
        std::memcpy(slot->id, id4, 4);
        slot->is_mine = is_whitelisted(true, slot->id);
        std::snprintf(slot->tag, sizeof(slot->tag), "CAR-TP");
        slot->first_s = uptime_s_;
    }
    slot->hits++;
    slot->last_s = uptime_s_;
    update_entity_metrics(*slot);
    recount_followers();
    if (!items_[sel_].used) sel_ = static_cast<size_t>(slot - items_.data());
    refresh();
}

void ConvoyWatchView::on_gps(const GPSPosDataMessage& msg) {
    if (msg.lat != 0.0f || msg.lon != 0.0f) {
        my_lat_ = msg.lat; my_lon_ = msg.lon; has_live_gps_ = true;
        if (!has_leg_gps_) {
            leg_lat_ = my_lat_; leg_lon_ = my_lon_; has_leg_gps_ = true;
        } else if (approx_dist_m(leg_lat_, leg_lon_, my_lat_, my_lon_) >= 150u) {
            leg_lat_ = my_lat_; leg_lon_ = my_lon_;
            advance_leg("GPS 150m");
            return;
        }
        refresh();
    }
}

void ConvoyWatchView::on_tick_second() {
    uptime_s_++;
    cycle_sec_++;
    if (!active_tpms_) {
        if ((cycle_sec_ % 2) == 0) {
            ble_ch_ = (ble_ch_ == 37) ? 38 : ((ble_ch_ == 38) ? 39 : 37);
            int64_t f = (ble_ch_ == 37) ? 2402000000LL : ((ble_ch_ == 38) ? 2426000000LL : 2480000000LL);
            receiver_model.set_target_frequency(f);
            baseband::set_btlerx(ble_ch_);
        }
        if (mode_ == ConvoyMode::AUTO_DUAL && cycle_sec_ >= 8) {
            enter_sensor(true);
            return;
        }
    } else {
        if ((cycle_sec_ % 3) == 0) {
            tpms_433_ = !tpms_433_;
            receiver_model.set_target_frequency(tpms_433_ ? 433920000LL : 315000000LL);
        }
        if (mode_ == ConvoyMode::AUTO_DUAL && cycle_sec_ >= 6) {
            enter_sensor(false);
            return;
        }
    }
    refresh();
}

void ConvoyWatchView::refresh() {
    canvas.set_state(mode_, active_tpms_, uptime_s_, cur_leg_,
                     &items_, cnt_, sel_, followers_,
                     has_live_gps_ || has_home_gps_, has_live_gps_, my_lat_, my_lon_,
                     status_str_.c_str());
}

}  // namespace ui::external_app::convoy_watch
