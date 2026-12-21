/*
 * HORNET-1 Sensor Map - Passive Device Identifier & Live GPS Map Tracker Implementation
 */
#include "ui_sensor_map.hpp"

#include "portapack.hpp"
#include "audio.hpp"
#include "string_format.hpp"
#include "file_path.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace portapack;
using namespace ui;

namespace ui::external_app::sensor_map {

static constexpr float kDeg2Rad = 0.0174532925f;

static void load_saved_home(float& lat_io, float& lon_io) {
    File f;
    if (f.open(gps_dir / u"HOME.TXT", true, false).is_valid()) return;
    char buf[64]{};
    auto res = f.read(buf, sizeof(buf) - 1);
    if (!res.is_ok() || res.value() < 5) return;
    float la = 0.0f, lo = 0.0f;
    // Compact manual float parser (avoids sscanf bloat)
    const char* p = buf;
    auto parse_f = [](const char*& s, float& out) -> bool {
        bool neg = false;
        while (*s == ' ' || *s == '\t') ++s;
        if (*s == '-') { neg = true; ++s; }
        else if (*s == '+') ++s;
        if (*s < '0' || *s > '9') return false;
        float v = 0.0f;
        while (*s >= '0' && *s <= '9') { v = v * 10.0f + static_cast<float>(*s - '0'); ++s; }
        if (*s == '.') {
            ++s;
            float mul = 0.1f;
            while (*s >= '0' && *s <= '9') { v += static_cast<float>(*s - '0') * mul; mul *= 0.1f; ++s; }
        }
        out = neg ? -v : v;
        return true;
    };
    if (parse_f(p, la) && *p == ',') {
        ++p;
        if (parse_f(p, lo) && la >= -85.0f && la <= 85.0f && lo >= -180.0f && lo <= 180.0f) {
            lat_io = la;
            lon_io = lo;
        }
    }
}


static int64_t ble_ch_freq(uint8_t ch) {
    if (ch == 37) return 2402000000LL;
    if (ch == 38) return 2426000000LL;
    return 2480000000LL;
}

static bool has_ci_sub(const char* hay, const char* needle) {
    if (!hay || !needle || !*needle) return false;
    for (size_t i = 0; hay[i]; ++i) {
        size_t j = 0;
        while (needle[j] && hay[i + j]) {
            char a = hay[i + j];
            char b = needle[j];
            if (a >= 'A' && a <= 'Z') a = static_cast<char>(a + 32);
            if (b >= 'A' && b <= 'Z') b = static_cast<char>(b + 32);
            if (a != b) break;
            ++j;
        }
        if (!needle[j]) return true;
    }
    return false;
}

static void copy_str(char* dst, size_t max_len, const char* src) {
    if (!dst || max_len == 0) return;
    size_t i = 0;
    while (src && src[i] && i + 1 < max_len) {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = '\0';
}

__attribute__((optimize("no-tree-switch-conversion")))
static const char* tpms_make(tpms::Reading::Type t) {
    if (t == tpms::Reading::Type::Schrader) return "SCHRAD";
    if (t == tpms::Reading::Type::GMC_96) return "GM/CHV";
    if (t == tpms::Reading::Type::Toyota) return "TOYOTA";
    if (t == tpms::Reading::Type::Ford) return "FORD";
    if (t == tpms::Reading::Type::Nissan) return "NISSAN";
    if (t == tpms::Reading::Type::Kia) return "KIA";
    if (t == tpms::Reading::Type::Hyundai_VDO || t == tpms::Reading::Type::Elantra2012) return "HYUNDA";
    if (t == tpms::Reading::Type::Renault || t == tpms::Reading::Type::Renault_0435R) return "RENAUL";
    if (t == tpms::Reading::Type::Citroen) return "CITROE";
    if (t == tpms::Reading::Type::Jansite || t == tpms::Reading::Type::Jansite_Solar) return "JANSIT";
    if (t == tpms::Reading::Type::FLM_64 || t == tpms::Reading::Type::FLM_72 || t == tpms::Reading::Type::FLM_80) return "TIRE";
    return "TPMS";
}

// Plain-English BLE Device Classifier (Vendor Company IDs, Apple Continuity subtypes, Service UUIDs & Names)
static void classify_ble(const uint8_t* data, uint8_t len, char* type_out, char* name_out, uint8_t& flags_out) {
    if (type_out[0] == '\0') copy_str(type_out, 8, "BLE");

    uint8_t i = 0;
    while (i + 1 < len) {
        uint8_t flen = data[i];
        if (flen == 0 || i + flen >= len) break;
        uint8_t ftype = data[i + 1];

        // Local device name (short or complete)
        if ((ftype == 0x08 || ftype == 0x09) && flen > 1) {
            uint8_t ncopy = static_cast<uint8_t>(flen - 1);
            if (ncopy > 11) ncopy = 11;
            for (uint8_t k = 0; k < ncopy; ++k) {
                char c = static_cast<char>(data[i + 2 + k]);
                name_out[k] = (c >= 32 && c <= 126) ? c : '.';
            }
            name_out[ncopy] = '\0';

            if (has_ci_sub(name_out, "flipper")) { copy_str(type_out, 8, "FLIPPR"); flags_out |= 0x01; }
            else if (has_ci_sub(name_out, "airtag")) { copy_str(type_out, 8, "AIRTAG"); flags_out |= 0x01; }
            else if (has_ci_sub(name_out, "tile")) { copy_str(type_out, 8, "TILE!"); flags_out |= 0x01; }
            else if (has_ci_sub(name_out, "tesla")) { copy_str(type_out, 8, "TESLA"); }
            else if (has_ci_sub(name_out, "ring") || has_ci_sub(name_out, "wyze") ||
                     has_ci_sub(name_out, "blink") || has_ci_sub(name_out, "arlo") ||
                     has_ci_sub(name_out, "gopro") || has_ci_sub(name_out, "cam")) {
                copy_str(type_out, 8, "CAMERA"); flags_out |= 0x01;
            }
            else if (has_ci_sub(name_out, "airpod") || has_ci_sub(name_out, "buds") ||
                     has_ci_sub(name_out, "bose") || has_ci_sub(name_out, "jbl") ||
                     has_ci_sub(name_out, "beats")) { copy_str(type_out, 8, "AUDIO"); }
            else if (has_ci_sub(name_out, "watch") || has_ci_sub(name_out, "band") ||
                     has_ci_sub(name_out, "fitbit")) { copy_str(type_out, 8, "WATCH"); }
            else if (has_ci_sub(name_out, "dji") || has_ci_sub(name_out, "mavic") ||
                     has_ci_sub(name_out, "autel")) { copy_str(type_out, 8, "DRONE!"); flags_out |= 0x01; }
            else if (has_ci_sub(name_out, "nest") || has_ci_sub(name_out, "arlo") ||
                     has_ci_sub(name_out, "eufy") || has_ci_sub(name_out, "reolink")) { copy_str(type_out, 8, "CAMERA"); flags_out |= 0x01; }
            else if (has_ci_sub(name_out, "sonos") || has_ci_sub(name_out, "echo") ||
                     has_ci_sub(name_out, "homepod")) { copy_str(type_out, 8, "SPEAKR"); }
            else if (has_ci_sub(name_out, "hue") || has_ci_sub(name_out, "wiz") ||
                     has_ci_sub(name_out, "govee")) { copy_str(type_out, 8, "LIGHT"); }
            else if (has_ci_sub(name_out, "print") || has_ci_sub(name_out, "hp ")) { copy_str(type_out, 8, "PRINT"); }
            else if (has_ci_sub(name_out, "tv") || has_ci_sub(name_out, "roku") ||
                     has_ci_sub(name_out, "bravia") || has_ci_sub(name_out, "vizio")) { copy_str(type_out, 8, "SMRTV"); }
            else if (has_ci_sub(name_out, "lock") || has_ci_sub(name_out, "yale") ||
                     has_ci_sub(name_out, "august")) { copy_str(type_out, 8, "LOCK"); }
            else if (has_ci_sub(name_out, "esp")) { copy_str(type_out, 8, "ESP32"); }
            else if (has_ci_sub(name_out, "obd") || has_ci_sub(name_out, "car")) { copy_str(type_out, 8, "CAR-BT"); }
        }
        // Manufacturer Specific Data (0xFF)
        else if (ftype == 0xFF && flen >= 4) {
            uint16_t cid = static_cast<uint16_t>(data[i + 2] | (data[i + 3] << 8));
            if (cid == 0x004C) {
                uint8_t sub = (flen >= 5) ? data[i + 4] : 0;
                if (sub == 0x12 || sub == 0x19) { copy_str(type_out, 8, "AIRTAG"); flags_out |= 0x01; }
                else if (sub == 0x07) copy_str(type_out, 8, "AIRPOD");
                else if (sub == 0x10) copy_str(type_out, 8, "IPHONE");
                else if (sub == 0x0C) copy_str(type_out, 8, "MAC/PC");
                else if (sub == 0x09) copy_str(type_out, 8, "APPLTV");
                else if (std::strcmp(type_out, "BLE") == 0) copy_str(type_out, 8, "APPLE");
            }
            else if (cid == 0x0075 && std::strcmp(type_out, "SMRTAG") != 0) copy_str(type_out, 8, "SAMSNG");
            else if (cid == 0x00E0) copy_str(type_out, 8, "ANDRD");
            else if (cid == 0x0006) copy_str(type_out, 8, "WIN-PC");
            else if (cid == 0x0171) copy_str(type_out, 8, "AMAZON");
            else if (cid == 0x0087) copy_str(type_out, 8, "GARMIN");
            else if (cid == 0x0157) copy_str(type_out, 8, "XIAOMI");
            else if (cid == 0x012D) copy_str(type_out, 8, "SONY");
            else if (cid == 0x009E) copy_str(type_out, 8, "BOSE");
            else if (cid == 0x02E5) copy_str(type_out, 8, "ESP32");
            else if (cid == 0x0059) copy_str(type_out, 8, "IOT");
            else if (cid == 0x058E || cid == 0x01AB) copy_str(type_out, 8, "META");
        }
        // 16-bit Service UUIDs & Service Data (Trackers, Drones, HID, Fitness)
        else if ((ftype == 0x02 || ftype == 0x03 || ftype == 0x16) && flen >= 3) {
            uint16_t u16 = static_cast<uint16_t>(data[i + 2] | (data[i + 3] << 8));
            if (u16 == 0xFFFA) { copy_str(type_out, 8, "DRONE!"); flags_out |= 0x01; }
            else if (u16 == 0xFEED) { copy_str(type_out, 8, "TILE!"); flags_out |= 0x01; }
            else if (u16 == 0xFD5A) { copy_str(type_out, 8, "SMRTAG"); flags_out |= 0x01; }
            else if (u16 == 0x3081 || u16 == 0x3082) { copy_str(type_out, 8, "FLIPPR"); flags_out |= 0x01; }
            else if (u16 == 0x1812) copy_str(type_out, 8, "KB/MSE");
            else if (u16 == 0x180D) copy_str(type_out, 8, "WATCH");
            else if (u16 == 0xFEAA || u16 == 0xFCF1) { copy_str(type_out, 8, "BEACON"); flags_out |= 0x01; }
        }

        i = static_cast<uint8_t>(i + flen + 1);
    }
}

/* SensorListCanvas ******************************************************/

void SensorListCanvas::set_data(const std::array<CapturedSensor, MAX_ITEMS>* items,
                                size_t selected, size_t count, ScanBand band, bool has_gps, uint8_t anim_pos) {
    items_ = items;
    selected_ = selected;
    count_ = count;
    band_ = band;
    has_gps_ = has_gps;
    anim_pos_ = anim_pos;
    set_dirty();
}

void SensorListCanvas::paint(Painter& painter) {
    const auto r = screen_rect();
    const Color bg{10, 10, 12};
    const Color gold{255, 192, 0};
    const Color amber{232, 128, 0};
    const Color dim{130, 122, 104};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, amber);

    // 3D Column Header + Live Animated RF Sniffer Comet
    painter.fill_rectangle({r.left() + 1, r.top() + 1, r.width() - 2, 13}, Color{28, 22, 12});
    const int16_t comet_x = static_cast<int16_t>(r.left() + 2 + ((anim_pos_ * 17) % 192));
    painter.fill_rectangle({r.left() + 1, r.top() + 14, r.width() - 2, 2}, Color{22, 18, 12});
    painter.fill_rectangle({comet_x, r.top() + 14, 42, 2}, (band_ == ScanBand::BLE_24G) ? Color::cyan() : gold);
    painter.draw_string({static_cast<Coord>(r.left() + 4), static_cast<Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, gold, Color{24, 20, 12},
                        "WHAT    ID/NAME      INFO     ST");

    if (!items_ || count_ == 0) {
        const char* msg1 = "LISTENING PASSIVELY...";
        const char* msg2 = (band_ == ScanBand::BLE_24G)
                               ? "Phones, AirTags, Audio, Cams"
                               : (band_ == ScanBand::APRS_144)
                                     ? "144.39 MHz APRS GPS Trackers"
                                     : "Passing Tire TPMS Sensors";
        painter.draw_string({static_cast<Coord>(r.left() + 26), static_cast<Coord>(r.top() + 72)},
                            ui::font::fixed_5x8, gold, bg, msg1);
        painter.draw_string({static_cast<Coord>(r.left() + 16), static_cast<Coord>(r.top() + 92)},
                            ui::font::fixed_5x8, dim, bg, msg2);
        painter.draw_string({static_cast<Coord>(r.left() + 14), static_cast<Coord>(r.top() + 118)},
                            ui::font::fixed_5x8, Color::cyan(), bg,
                            "MODE=Switch Band | MAP=GPS Pins");
        painter.draw_string({static_cast<Coord>(r.left() + 18), static_cast<Coord>(r.top() + 134)},
                            ui::font::fixed_5x8, Color::green(), bg,
                            "100% Passive RX [SAFE]");
        return;
    }

    // Collect active indices so rows are packed cleanly
    size_t idx_list[MAX_ITEMS];
    size_t n = 0;
    for (size_t i = 0; i < MAX_ITEMS; ++i) {
        if ((*items_)[i].used) idx_list[n++] = i;
    }

    constexpr size_t VISIBLE = 12;
    size_t sel_pos = 0;
    for (size_t i = 0; i < n; ++i) {
        if (idx_list[i] == selected_) { sel_pos = i; break; }
    }
    size_t start = (sel_pos >= VISIBLE) ? (sel_pos - VISIBLE + 1) : 0;

    for (size_t row = 0; row < VISIBLE && (start + row) < n; ++row) {
        const auto& s = (*items_)[idx_list[start + row]];
        const bool is_sel = (idx_list[start + row] == selected_);
        const int16_t y = static_cast<int16_t>(r.top() + 16 + row * 16);

        Color row_bg = is_sel ? Color{44, 34, 14} : ((row & 1) ? Color{14, 14, 18} : bg);
        if (s.flags & 0x02) row_bg = Color{52, 12, 12};  // FOLLOW ALERT red tint
        painter.fill_rectangle({r.left() + 1, y, r.width() - 2, 15}, row_bg);

        Color tc = Color::cyan();
        if (s.flags & 0x02) tc = Color{255, 72, 56};       // Following!
        else if (s.flags & 0x01) tc = Color{255, 64, 144}; // Tracker/Cam/Drone
        else if (s.kind == SensorKind::TPMS) tc = gold;
        else if (s.kind == SensorKind::APRS) tc = Color::green();

        char info[12];
        if (s.kind == SensorKind::TPMS) {
            if (s.psi >= 0) std::snprintf(info, sizeof(info), "%2dPSI", static_cast<int>(s.psi));
            else copy_str(info, sizeof(info), "TIRE ");
        } else if (s.kind == SensorKind::APRS) {
            copy_str(info, sizeof(info), "GPS! ");
        } else {
            const char* dist = (s.sig_pct >= 72) ? "CLS" : (s.sig_pct >= 42 ? "RM " : "FAR");
            std::snprintf(info, sizeof(info), "%2u%% %s", static_cast<unsigned>(s.sig_pct), dist);
        }

        const char* st = (s.flags & 0x02) ? "FLW" : ((s.flags & 0x04) ? "PIN" : "RX ");

        char line[48];
        std::snprintf(line, sizeof(line), "%-6.6s %-10.10s %-7.7s %-3.3s",
                      s.type_tag, s.label, info, st);
        painter.draw_string({static_cast<Coord>(r.left() + 4), static_cast<Coord>(y + 3)},
                            ui::font::fixed_5x8, tc, row_bg, line);
    }
}

/* SensorMapView *********************************************************/

float SensorMapView::dist_m(float lat1, float lon1, float lat2, float lon2) {
    const float dlat = (lat2 - lat1) * 111320.0f;
    const float cos_lat = std::cos(((lat1 + lat2) * 0.5f) * kDeg2Rad);
    const float dlon = (lon2 - lon1) * 111320.0f * cos_lat;
    return std::sqrt(dlat * dlat + dlon * dlon);
}

uint8_t SensorMapView::db_to_pct(int32_t db) {
    // Typical BLE RX max_dB spans approx -95..-25 dB
    int32_t p = ((db + 95) * 100) / 70;
    if (p < 5) p = 5;
    if (p > 99) p = 99;
    return static_cast<uint8_t>(p);
}

bool SensorMapView::parse_aprs_pos(const std::string& info, float& out_lat, float& out_lon) {
    if (info.size() < 19) return false;
    const char dti = info[0];
    size_t st = 1;
    if (dti == '/' || dti == '@') st = 8;
    else if (dti != '!' && dti != '=') return false;
    if (st + 18 > info.size()) return false;

    auto dig = [](char c) { return c >= '0' && c <= '9'; };
    if (dig(info[st]) && dig(info[st + 1]) && dig(info[st + 2]) && dig(info[st + 3]) &&
        info[st + 4] == '.' && (info[st + 7] == 'N' || info[st + 7] == 'S') &&
        dig(info[st + 9]) && dig(info[st + 10]) && dig(info[st + 11]) &&
        dig(info[st + 12]) && dig(info[st + 13]) && info[st + 14] == '.' &&
        (info[st + 17] == 'E' || info[st + 17] == 'W')) {
        auto d2 = [&](size_t i) { return (info[i] - '0') * 10 + (info[i + 1] - '0'); };
        float lat = static_cast<float>(d2(st)) +
                    (static_cast<float>(d2(st + 2)) + static_cast<float>(d2(st + 5)) * 0.01f) / 60.0f;
        if (info[st + 7] == 'S') lat = -lat;
        float lon = static_cast<float>((info[st + 9] - '0') * 100 + d2(st + 10)) +
                    (static_cast<float>(d2(st + 12)) + static_cast<float>(d2(st + 15)) * 0.01f) / 60.0f;
        if (info[st + 17] == 'W') lon = -lon;
        if (lat >= -90.0f && lat <= 90.0f && lon >= -180.0f && lon <= 180.0f) {
            out_lat = lat;
            out_lon = lon;
            return true;
        }
    }
    return false;
}

SensorMapView::SensorMapView(NavigationView& nav) : nav_{nav} {
    add_children({
        &txt_band, &txt_gps, &txt_cap, &txt_flw,
        &txt_latest, &txt_sub,
        &list_view, &geomap,
        &btn_mode, &btn_view, &btn_log, &btn_find, &btn_clr,
    });

    txt_band.set_style(Theme::getInstance()->fg_yellow);
    txt_gps.set_style(Theme::getInstance()->fg_light);
    txt_cap.set_style(Theme::getInstance()->fg_cyan);
    txt_flw.set_style(Theme::getInstance()->fg_green);
    txt_latest.set_style(Theme::getInstance()->fg_yellow);
    txt_sub.set_style(Theme::getInstance()->fg_light);

    geomap.set_focusable(true);
    geomap.set_hide_center_marker(true);
    geomap.init();
    load_saved_home(my_lat_, my_lon_);
    geomap.move(my_lon_, my_lat_);
    if (geomap.using_osm()) geomap.set_osm_zoom(13); else geomap.set_zoom(16);
    geomap.clear_markers();
    geomap.hidden(true);  // Default to plain-English identified device LIST; 1 tap flips to MAP

    btn_mode.on_select = [this](Button&) {
        uint8_t nxt = (static_cast<uint8_t>(band_) + 1u) % static_cast<uint8_t>(ScanBand::COUNT);
        set_band(static_cast<ScanBand>(nxt));
    };

    btn_view.on_select = [this](Button&) { toggle_view(); };

    btn_log.on_select = [this](Button&) {
        logging_ = !logging_;
        btn_log.set_text(logging_ ? "LOG*" : "LOG");
        if (logging_) {
            ensure_directory(logs_dir);
            File f;
            auto p = logs_dir / u"SENSOR_MAP.CSV";
            if (!std::filesystem::file_exists(p)) {
                if (!f.create(p).is_valid()) {
                    f.write_line("TIME,KIND,TYPE,ID,SIG_PCT,PSI,TEMP_F,HITS,LAT,LON,MOVED_M,FOLLOW");
                }
            }
        }
        update_hud();
    };

    btn_find.on_select = [this](Button&) {
        if (!show_map_) toggle_view();
        if (selected_ < MAX_ITEMS && items_[selected_].used && (items_[selected_].flags & 0x04)) {
            geomap.set_manual_panning(true);
            geomap.move(items_[selected_].last_lon, items_[selected_].last_lat);
            geomap.refresh();
        } else {
            geomap.set_manual_panning(false);
            geomap.move(my_lon_, my_lat_);
            geomap.refresh();
        }
    };

    btn_clr.on_select = [this](Button&) {
        for (auto& it : items_) it = CapturedSensor{};
        count_ = 0;
        selected_ = 0;
        follow_count_ = 0;
        total_rx_ = 0;
        geomap.clear_markers();
        if (show_map_) geomap.refresh();
        list_view.set_data(&items_, selected_, count_, band_, has_gps_, ++anim_tick_);
        update_hud();
    };

    sig_tick_ = rtc_time::signal_tick_second += [this]() { this->on_tick_second(); };

    set_band(ScanBand::BLE_24G);
}

SensorMapView::~SensorMapView() {
    rtc_time::signal_tick_second -= sig_tick_;
    stop_rf();
}

void SensorMapView::focus() {
    if (show_map_) geomap.focus();
    else btn_mode.focus();
}

bool SensorMapView::on_encoder(const EncoderEvent delta) {
    if (show_map_) return false;  // Let GeoMap zoom/pan in map mode
    if (count_ == 0) return true;
    for (size_t step = 0; step < MAX_ITEMS; ++step) {
        if (delta > 0) selected_ = (selected_ + 1) % MAX_ITEMS;
        else selected_ = (selected_ == 0) ? (MAX_ITEMS - 1) : (selected_ - 1);
        if (items_[selected_].used) break;
    }
    list_view.set_data(&items_, selected_, count_, band_, has_gps_, ++anim_tick_);
    update_hud();
    return true;
}

void SensorMapView::toggle_view() {
    show_map_ = !show_map_;
    list_view.hidden(show_map_);
    geomap.hidden(!show_map_);
    btn_view.set_text(show_map_ ? "LIST" : "MAP");
    if (show_map_) {
        rebuild_markers();
        geomap.refresh();
        geomap.focus();
    } else {
        list_view.set_data(&items_, selected_, count_, band_, has_gps_, ++anim_tick_);
        btn_mode.focus();
    }
    update_hud();
}

void SensorMapView::stop_rf() {
    if (rf_running_) {
        receiver_model.disable();
        audio::output::stop();
        baseband::shutdown();
        rf_running_ = false;
    }
}

void SensorMapView::set_band(ScanBand b) {
    stop_rf();
    band_ = b;
    hop_sec_ = 0;

    if (b == ScanBand::BLE_24G) {
        ble_ch_ = 37;
        baseband::run_image(portapack::spi_flash::image_tag_btle_rx);
        receiver_model.set_modulation(ReceiverModel::Mode::WidebandFMAudio);
        receiver_model.set_sampling_rate(4000000);
        receiver_model.set_baseband_bandwidth(4000000);
        receiver_model.set_lna(32);
        receiver_model.set_vga(32);
        receiver_model.set_rf_amp(false);
        receiver_model.set_target_frequency(ble_ch_freq(ble_ch_));
        receiver_model.enable();
        baseband::set_btlerx(ble_ch_);
        txt_band.set("BLE 2.4");
    } else if (b == ScanBand::TPMS_315 || b == ScanBand::TPMS_433) {
        baseband::run_image(portapack::spi_flash::image_tag_tpms);
        receiver_model.set_sampling_rate(2457600);
        receiver_model.set_baseband_bandwidth(1750000);
        receiver_model.set_lna(32);
        receiver_model.set_vga(32);
        receiver_model.set_rf_amp(false);
        receiver_model.set_target_frequency(b == ScanBand::TPMS_315 ? 315000000LL : 433920000LL);
        receiver_model.enable();
        txt_band.set(b == ScanBand::TPMS_315 ? "TPMS315" : "TPMS433");
    } else {
        baseband::run_image(portapack::spi_flash::image_tag_aprs_rx);
        receiver_model.set_sampling_rate(3072000);
        receiver_model.set_baseband_bandwidth(1750000);
        receiver_model.set_lna(32);
        receiver_model.set_vga(32);
        receiver_model.set_rf_amp(false);
        receiver_model.set_target_frequency(144390000LL);
        baseband::set_aprs(1200);
        audio::output::mute();
        receiver_model.enable();
        txt_band.set("APRS144");
    }

    rf_running_ = true;
    list_view.set_data(&items_, selected_, count_, band_, has_gps_, ++anim_tick_);
    update_hud();
}

void SensorMapView::on_tick_second() {
    for (auto& it : items_) {
        if (it.used && it.age_s < 9999) it.age_s++;
    }
    // Auto-hop BLE advertising channels 37 -> 38 -> 39 every 2 seconds
    if (rf_running_ && band_ == ScanBand::BLE_24G) {
        if (++hop_sec_ >= 2) {
            hop_sec_ = 0;
            ble_ch_ = (ble_ch_ == 37) ? 38 : ((ble_ch_ == 38) ? 39 : 37);
            receiver_model.set_target_frequency(ble_ch_freq(ble_ch_));
            baseband::set_btlerx(ble_ch_);
        }
    }
}

void SensorMapView::on_gps(const GPSPosDataMessage* msg) {
    if (!msg) return;
    if (msg->lat < -90.0f || msg->lat > 90.0f || msg->lon < -180.0f || msg->lon > 180.0f) return;
    my_lat_ = msg->lat;
    my_lon_ = msg->lon;
    my_sats_ = msg->satinuse;
    has_gps_ = true;

    geomap.update_my_position(my_lat_, my_lon_, msg->altitude);
    if (show_map_ && !geomap.manual_panning()) {
        geomap.move(my_lon_, my_lat_);
        geomap.refresh();
    }
    update_hud();
}

CapturedSensor* SensorMapView::upsert_sensor(SensorKind kind, uint32_t khi, uint32_t klo) {
    CapturedSensor* free_slot = nullptr;
    CapturedSensor* oldest = &items_[0];
    for (auto& s : items_) {
        if (s.used && s.kind == kind && s.key_hi == khi && s.key_lo == klo) {
            return &s;
        }
        if (!s.used && !free_slot) free_slot = &s;
        if (s.used && s.age_s > oldest->age_s) oldest = &s;
    }
    CapturedSensor* slot = free_slot ? free_slot : oldest;
    if (!slot->used) count_++;
    *slot = CapturedSensor{};
    slot->used = true;
    slot->kind = kind;
    slot->key_hi = khi;
    slot->key_lo = klo;
    return slot;
}

void SensorMapView::stamp_gps(CapturedSensor& s, float lat, float lon, bool explicit_pos) {
    if (!explicit_pos && !has_gps_) return;
    const float use_lat = explicit_pos ? lat : my_lat_;
    const float use_lon = explicit_pos ? lon : my_lon_;
    if (!(s.flags & 0x04)) {
        s.first_lat = use_lat;
        s.first_lon = use_lon;
        s.flags |= 0x04;
    } else {
        float dm = dist_m(s.first_lat, s.first_lon, use_lat, use_lon);
        uint32_t im = static_cast<uint32_t>(dm);
        if (im > s.moved_m) s.moved_m = im;
        // Flag potential persistent follower if same TPMS/BLE seen >150m away from first sighting
        if (!explicit_pos && s.hits >= 2 && s.moved_m >= 150u && !(s.flags & 0x02)) {
            s.flags |= 0x02;
            follow_count_++;
        }
    }
    s.last_lat = use_lat;
    s.last_lon = use_lon;
}

void SensorMapView::log_csv_row(const CapturedSensor& s) {
    if (!logging_) return;
    File f;
    auto err = f.append(logs_dir / u"SENSOR_MAP.CSV");
    if (err.is_valid()) return;
    const auto dt = rtc_time::now();
    const char* ks = (s.kind == SensorKind::TPMS) ? "TPMS" : (s.kind == SensorKind::APRS ? "APRS" : "BLE");
    char line[128];
    std::snprintf(line, sizeof(line),
                  "%02u:%02u:%02u,%s,%s,%s,%u,%d,%d,%u,%.5f,%.5f,%lu,%u",
                  static_cast<unsigned>(dt.hour()), static_cast<unsigned>(dt.minute()), static_cast<unsigned>(dt.second()),
                  ks, s.type_tag, s.label,
                  static_cast<unsigned>(s.sig_pct),
                  static_cast<int>(s.psi), static_cast<int>(s.temp_f),
                  static_cast<unsigned>(s.hits),
                  static_cast<double>(s.last_lat), static_cast<double>(s.last_lon),
                  static_cast<unsigned long>(s.moved_m),
                  static_cast<unsigned>((s.flags & 0x02) ? 1 : 0));
    f.write_line(line);
}

void SensorMapView::on_ble(const BlePacketData* pkt) {
    if (!pkt || band_ != ScanBand::BLE_24G) return;
    total_rx_++;

    uint32_t khi = (static_cast<uint32_t>(pkt->macAddress[0]) << 16) |
                   (static_cast<uint32_t>(pkt->macAddress[1]) << 8) |
                   static_cast<uint32_t>(pkt->macAddress[2]);
    uint32_t klo = (static_cast<uint32_t>(pkt->macAddress[3]) << 16) |
                   (static_cast<uint32_t>(pkt->macAddress[4]) << 8) |
                   static_cast<uint32_t>(pkt->macAddress[5]);

    auto* s = upsert_sensor(SensorKind::BLE, khi, klo);
    s->hits++;
    s->age_s = 0;
    s->sig_pct = db_to_pct(pkt->max_dB);
    s->last_db = static_cast<int8_t>(pkt->max_dB < -120 ? -120 : (pkt->max_dB > 0 ? 0 : pkt->max_dB));

    if (s->label[0] == '\0') {
        std::snprintf(s->label, sizeof(s->label), "%02X%02X:%02X%02X",
                      pkt->macAddress[2], pkt->macAddress[3],
                      pkt->macAddress[4], pkt->macAddress[5]);
    }
    classify_ble(pkt->data, pkt->dataLen, s->type_tag, s->label, s->flags);
    stamp_gps(*s, 0.0f, 0.0f, false);

    if (!items_[selected_].used) selected_ = static_cast<size_t>(s - items_.data());
    if (s->hits == 1 || (s->hits % 10) == 0) log_csv_row(*s);

    if (show_map_) rebuild_markers();
    else list_view.set_data(&items_, selected_, count_, band_, has_gps_, ++anim_tick_);
    update_hud();
}

void SensorMapView::on_tpms(const TPMSPacketMessage* msg) {
    if (!msg || (band_ != ScanBand::TPMS_315 && band_ != ScanBand::TPMS_433)) return;
    tpms::Packet pkt{msg->packet, msg->signal_type};
    auto r_opt = pkt.reading();
    if (!r_opt.is_valid()) return;

    const auto r = r_opt.value();
    uint32_t sid = r.id().value();
    total_rx_++;

    auto* s = upsert_sensor(SensorKind::TPMS, sid, static_cast<uint32_t>(r.type()));
    s->hits++;
    s->age_s = 0;
    s->sig_pct = 90;
    copy_str(s->type_tag, sizeof(s->type_tag), tpms_make(r.type()));
    std::snprintf(s->label, sizeof(s->label), "%08lX", static_cast<unsigned long>(sid));
    if (r.pressure().is_valid()) s->psi = static_cast<int16_t>(r.pressure().value().psi());
    if (r.temperature().is_valid()) s->temp_f = static_cast<int16_t>(r.temperature().value().fahrenheit());

    stamp_gps(*s, 0.0f, 0.0f, false);
    selected_ = static_cast<size_t>(s - items_.data());
    log_csv_row(*s);

    if (show_map_) rebuild_markers();
    else list_view.set_data(&items_, selected_, count_, band_, has_gps_, ++anim_tick_);
    update_hud();
}

void SensorMapView::on_aprs(const APRSPacketMessage* msg) {
    if (!msg || band_ != ScanBand::APRS_144) return;
    aprs::APRSPacket pkt = msg->packet;
    float lat = 0.0f, lon = 0.0f;
    if (!parse_aprs_pos(pkt.get_information_text_formatted(), lat, lon)) return;

    total_rx_++;
    std::string call = pkt.get_source_formatted();
    if (call.empty()) call = "APRS";
    uint32_t h = 2166136261u;
    for (char c : call) { h ^= static_cast<uint8_t>(c); h *= 16777619u; }

    auto* s = upsert_sensor(SensorKind::APRS, h, 0);
    s->hits++;
    s->age_s = 0;
    s->sig_pct = 95;
    copy_str(s->type_tag, sizeof(s->type_tag), "RADIO");
    copy_str(s->label, sizeof(s->label), call.c_str());

    stamp_gps(*s, lat, lon, true);
    selected_ = static_cast<size_t>(s - items_.data());
    log_csv_row(*s);

    if (show_map_) {
        rebuild_markers();
        if (!has_gps_) {
            geomap.move(lon, lat);
            geomap.refresh();
        }
    } else {
        list_view.set_data(&items_, selected_, count_, band_, has_gps_, ++anim_tick_);
    }
    update_hud();
}

void SensorMapView::rebuild_markers() {
    geomap.clear_markers();
    for (size_t i = 0; i < MAX_ITEMS; ++i) {
        const auto& s = items_[i];
        if (!s.used || !(s.flags & 0x04)) continue;
        Color mc = Color::cyan();
        if (s.flags & 0x02) mc = Color::red();
        else if (s.flags & 0x01) mc = Color::magenta();
        else if (s.kind == SensorKind::TPMS) mc = Color::yellow();
        else if (s.kind == SensorKind::APRS) mc = Color::green();

        std::string tag = std::string(s.type_tag) + ":" + std::string(s.label);
        if (tag.size() > 11) tag.resize(11);
        GeoMarker m{s.last_lat, s.last_lon, INVALID_ANGLE, tag, mc};
        geomap.store_marker(m);
    }
    geomap.set_dirty();
}

void SensorMapView::update_hud() {
    if (has_gps_) {
        txt_gps.set("GPS OK");
        txt_gps.set_style(Theme::getInstance()->fg_green);
    } else {
        txt_gps.set("NO GPS");
        txt_gps.set_style(Theme::getInstance()->fg_light);
    }

    txt_cap.set("DEV:" + to_string_dec_uint(count_));
    txt_flw.set("FLW:" + to_string_dec_uint(follow_count_));
    txt_flw.set_style(follow_count_ > 0 ? Theme::getInstance()->fg_red : Theme::getInstance()->fg_green);

    if (selected_ < MAX_ITEMS && items_[selected_].used) {
        const auto& s = items_[selected_];
        char buf[34];
        if (s.kind == SensorKind::TPMS) {
            std::snprintf(buf, sizeof(buf), "%s %s %dPSI %dF [%u]",
                          s.type_tag, s.label,
                          static_cast<int>(s.psi >= 0 ? s.psi : 0),
                          static_cast<int>(s.temp_f > -900 ? s.temp_f : 0),
                          static_cast<unsigned>(s.hits));
        } else if (s.kind == SensorKind::APRS) {
            std::snprintf(buf, sizeof(buf), "APRS %s %.3f,%.3f",
                          s.label, static_cast<double>(s.last_lat), static_cast<double>(s.last_lon));
        } else {
            std::snprintf(buf, sizeof(buf), "%s %s %u%% %ddB %ux",
                          s.type_tag, s.label,
                          static_cast<unsigned>(s.sig_pct),
                          static_cast<int>(s.last_db),
                          static_cast<unsigned>(s.hits));
        }
        txt_latest.set(buf);
        txt_latest.set_style((s.flags & 0x02) ? Theme::getInstance()->fg_red
                             : ((s.flags & 0x01) ? Theme::getInstance()->fg_orange
                                                 : Theme::getInstance()->fg_yellow));

        if (s.flags & 0x02) {
            char fbuf[34];
            std::snprintf(fbuf, sizeof(fbuf), "!! FOLLOWING YOU: %lum !!", static_cast<unsigned long>(s.moved_m));
            txt_sub.set(fbuf);
            txt_sub.set_style(Theme::getInstance()->fg_red);
        } else if (s.flags & 0x04) {
            char gbuf[34];
            std::snprintf(gbuf, sizeof(gbuf), "PIN:%.4f,%.4f %s",
                          static_cast<double>(s.last_lat), static_cast<double>(s.last_lon),
                          logging_ ? "[LOG]" : "");
            txt_sub.set(gbuf);
            txt_sub.set_style(Theme::getInstance()->fg_green);
        } else {
            if (s.kind == SensorKind::BLE) {
                char mbuf[36];
                std::snprintf(mbuf, sizeof(mbuf), "MAC:%06lX%06lX %us ago",
                              static_cast<unsigned long>(s.key_hi),
                              static_cast<unsigned long>(s.key_lo),
                              static_cast<unsigned>(s.age_s));
                txt_sub.set(mbuf);
            } else {
                txt_sub.set(logging_ ? "LOGGING CSV | Plug GPS to pin" : "Scroll dial | Tap MAP / MODE");
            }
            txt_sub.set_style(Theme::getInstance()->fg_cyan);
        }
    } else {
        txt_latest.set(band_ == ScanBand::BLE_24G ? "Sniffing nearby BLE devices..."
                       : (band_ == ScanBand::APRS_144 ? "Listening 144.39MHz APRS..."
                                                      : "Listening for vehicle TPMS..."));
        txt_sub.set(has_gps_ ? "GPS LOCKED - Ready to pin MAP" : "Plug USB/I2C GPS for MAP pins");
        txt_sub.set_style(Theme::getInstance()->fg_light);
    }
}

}  // namespace ui::external_app::sensor_map
