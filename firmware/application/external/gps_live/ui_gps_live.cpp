/*
 * GH0STD34D GPS Live - Live Moving Own-GPS Map, Breadcrumb Trail & RF APRS Target Tracker
 */
#include "ui_gps_live.hpp"

#include "portapack.hpp"
#include "audio.hpp"
#include "string_format.hpp"
#include "file_path.hpp"

#include <cmath>
#include <cstring>

using namespace portapack;
using namespace ui;

namespace ui::external_app::gps_live {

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

static constexpr float kRad2Deg = 57.2957795f;

float GpsLiveView::approx_dist_meters(float lat1, float lon1, float lat2, float lon2) {
    const float dlat = (lat2 - lat1) * 111320.0f;
    const float cos_lat = std::cos(((lat1 + lat2) * 0.5f) * kDeg2Rad);
    const float dlon = (lon2 - lon1) * 111320.0f * cos_lat;
    return std::sqrt(dlat * dlat + dlon * dlon);
}

uint16_t GpsLiveView::approx_bearing_deg(float lat1, float lon1, float lat2, float lon2) {
    const float dlat = (lat2 - lat1);
    const float cos_lat = std::cos(((lat1 + lat2) * 0.5f) * kDeg2Rad);
    const float dlon = (lon2 - lon1) * cos_lat;
    float ang = std::atan2(dlon, dlat) * kRad2Deg;
    if (ang < 0.0f) ang += 360.0f;
    int32_t deg = static_cast<int32_t>(ang + 0.5f) % 360;
    if (deg < 0) deg += 360;
    return static_cast<uint16_t>(deg);
}

const char* GpsLiveView::compass_dir(uint16_t deg) {
    static constexpr const char* kDirs[8] = {"N ", "NE", "E ", "SE", "S ", "SW", "W ", "NW"};
    return kDirs[((deg + 22u) / 45u) & 7u];
}

bool GpsLiveView::parse_aprs_latlon(const std::string& info, float& out_lat, float& out_lon) {
    if (info.size() < 19) return false;
    const char dti = info[0];
    size_t start = 1;
    if (dti == '/' || dti == '@') {
        start = 8;  // skip 7-char DHM/HMS timestamp
    } else if (dti != '!' && dti != '=') {
        return false;
    }
    if (start + 18 > info.size()) return false;

    // Standard uncompressed APRS position: DDMM.mm[N|S] <sym> DDDMM.mm[E|W]
    auto is_dig = [](char c) { return c >= '0' && c <= '9'; };
    if (is_dig(info[start]) && is_dig(info[start + 1]) &&
        is_dig(info[start + 2]) && is_dig(info[start + 3]) &&
        info[start + 4] == '.' &&
        (info[start + 7] == 'N' || info[start + 7] == 'S') &&
        is_dig(info[start + 9]) && is_dig(info[start + 10]) && is_dig(info[start + 11]) &&
        is_dig(info[start + 12]) && is_dig(info[start + 13]) &&
        info[start + 14] == '.' &&
        (info[start + 17] == 'E' || info[start + 17] == 'W')) {
        auto d2 = [&](size_t i) -> int {
            int a = is_dig(info[i]) ? (info[i] - '0') : 0;
            int b = is_dig(info[i + 1]) ? (info[i + 1] - '0') : 0;
            return a * 10 + b;
        };
        float lat_deg = static_cast<float>(d2(start));
        float lat_min = static_cast<float>(d2(start + 2)) + static_cast<float>(d2(start + 5)) * 0.01f;
        float lat = lat_deg + lat_min / 60.0f;
        if (info[start + 7] == 'S') lat = -lat;

        int lon_d = (info[start + 9] - '0') * 100 + d2(start + 10);
        float lon_min = static_cast<float>(d2(start + 12)) + static_cast<float>(d2(start + 15)) * 0.01f;
        float lon = static_cast<float>(lon_d) + lon_min / 60.0f;
        if (info[start + 17] == 'W') lon = -lon;

        if (lat >= -90.0f && lat <= 90.0f && lon >= -180.0f && lon <= 180.0f) {
            out_lat = lat;
            out_lon = lon;
            return true;
        }
    }

    // Compressed Base-91 APRS position: <sym_tbl> YYYY XXXX <sym_code>
    if (start + 10 <= info.size()) {
        auto b91 = [&](size_t off) -> int32_t {
            int32_t v = 0;
            for (size_t k = 0; k < 4; ++k) {
                int c = static_cast<unsigned char>(info[off + k]) - 33;
                if (c < 0 || c > 90) return -1;
                v = v * 91 + c;
            }
            return v;
        };
        int32_t y = b91(start + 1);
        int32_t x = b91(start + 5);
        if (y >= 0 && x >= 0) {
            float lat = 90.0f - (static_cast<float>(y) / 380926.0f);
            float lon = -180.0f + (static_cast<float>(x) / 190463.0f);
            if (lat >= -90.0f && lat <= 90.0f && lon >= -180.0f && lon <= 180.0f) {
                out_lat = lat;
                out_lon = lon;
                return true;
            }
        }
    }
    return false;
}

GpsLiveView::GpsLiveView(NavigationView& nav)
    : nav_{nav} {
    add_children({
        &txt_fix,
        &txt_sats,
        &txt_spd,
        &txt_hdg,
        &txt_mode,
        &txt_coords,
        &txt_target,
        &geomap,
        &btn_mode,
        &btn_follow,
        &btn_center,
        &btn_log,
        &btn_clear,
    });

    txt_fix.set_style(Theme::getInstance()->fg_yellow);
    txt_sats.set_style(Theme::getInstance()->fg_cyan);
    txt_spd.set_style(Theme::getInstance()->fg_light);
    txt_hdg.set_style(Theme::getInstance()->fg_green);
    txt_mode.set_style(Theme::getInstance()->fg_cyan);
    txt_coords.set_style(Theme::getInstance()->fg_light);
    txt_target.set_style(Theme::getInstance()->fg_cyan);

    geomap.set_focusable(true);
    geomap.set_hide_center_marker(true);
    geomap.init();
    load_saved_home(my_lat_, my_lon_);
    geomap.move(my_lon_, my_lat_);
    if (geomap.using_osm()) geomap.set_osm_zoom(13); else geomap.set_zoom(16);
    geomap.clear_markers();

    geomap.on_move = [this](float, float, bool) {
        if (geomap.manual_panning() && follow_me_) {
            follow_me_ = false;
            
        }
        rebuild_map_markers();
    };

    btn_mode.on_select = [this](Button&) {
        uint8_t next = (static_cast<uint8_t>(mode_) + 1u) % static_cast<uint8_t>(GpsTrackMode::COUNT);
        set_mode(static_cast<GpsTrackMode>(next));
    };

    btn_follow.on_select = [this](Button&) {
        geomap.on_encoder(1);
        update_hud();
    };

    btn_center.on_select = [this](Button&) {
        geomap.on_encoder(-1);
        update_hud();
    };

    btn_log.on_select = [this](Button&) {
        static constexpr float kCityLat[8] = {39.9537f, 40.1251f, 40.7128f, 39.9526f, 25.7617f, 34.0522f, 41.8781f, 32.7767f};
        static constexpr float kCityLon[8] = {-74.1979f, -74.0487f, -74.0060f, -75.1652f, -80.1918f, -118.2437f, -87.6298f, -96.7970f};
        city_idx_ = static_cast<uint8_t>((city_idx_ + 1u) % 8u);
        my_lat_ = kCityLat[city_idx_];
        my_lon_ = kCityLon[city_idx_];
        geomap.set_manual_panning(false);
        geomap.move(my_lon_, my_lat_);
        if (geomap.using_osm()) geomap.set_osm_zoom(13);
        geomap.refresh();
        update_hud();
    };

    btn_clear.on_select = [this](Button&) {
        for (auto& pt : trail_) pt.valid = false;
        trail_head_ = 0;
        trail_count_ = 0;
        total_dist_m_ = 0;
        for (auto& t : targets_) t.used = false;
        target_count_ = 0;
        focus_target_ = -1;
        aprs_rx_count_ = 0;
        geomap.clear_markers();
        geomap.refresh();
        update_hud();
    };

    // Boot directly into APRS US (144.390 MHz) + Live Own-GPS reception
    set_mode(GpsTrackMode::APRS_US);
}

GpsLiveView::~GpsLiveView() {
    stop_rf_aprs();
}

void GpsLiveView::focus() {
    geomap.focus();
}

void GpsLiveView::start_rf_aprs(int64_t freq_hz) {
    stop_rf_aprs();
    baseband::run_image(portapack::spi_flash::image_tag_aprs_rx);
    receiver_model.set_target_frequency(freq_hz);
    receiver_model.set_sampling_rate(3072000);
    receiver_model.set_baseband_bandwidth(1750000);
    baseband::set_aprs(1200);
    audio::output::mute();
    receiver_model.enable();
    rf_running_ = true;
}

void GpsLiveView::stop_rf_aprs() {
    if (rf_running_) {
        receiver_model.disable();
        audio::output::stop();
        baseband::shutdown();
        rf_running_ = false;
    }
}

void GpsLiveView::set_mode(GpsTrackMode mode) {
    mode_ = mode;
    switch (mode_) {
        case GpsTrackMode::OWN_ONLY:
            stop_rf_aprs();
            btn_mode.set_text("OWN");
            txt_mode.set("OWN ");
            break;
        case GpsTrackMode::APRS_US:
            start_rf_aprs(144390000LL);
            btn_mode.set_text("US");
            txt_mode.set("144.39");
            break;
        case GpsTrackMode::APRS_EU:
            start_rf_aprs(144800000LL);
            btn_mode.set_text("EU  ");
            txt_mode.set("144.80");
            break;
        case GpsTrackMode::APRS_ISS:
            start_rf_aprs(145825000LL);
            btn_mode.set_text("ISS ");
            txt_mode.set("145.82");
            break;
        default:
            break;
    }
    update_hud();
}

void GpsLiveView::log_track_point(float lat, float lon, int32_t alt, int32_t spd, uint8_t sats) {
    if (!logging_) return;
    ensure_directory(gps_dir);
    File f;
    auto err = f.append(gps_dir / u"LIVE_TRACK.CSV");
    if (err.is_valid()) return;
    rtc::RTC dt;
    rtcGetTime(&RTCD1, &dt);
    std::string line = to_string_dec_uint(dt.year(), 4, '0') + "-" +
                       to_string_dec_uint(dt.month(), 2, '0') + "-" +
                       to_string_dec_uint(dt.day(), 2, '0') + "T" +
                       to_string_dec_uint(dt.hour(), 2, '0') + ":" +
                       to_string_dec_uint(dt.minute(), 2, '0') + ":" +
                       to_string_dec_uint(dt.second(), 2, '0') + "," +
                       to_string_decimal(lat, 6) + "," +
                       to_string_decimal(lon, 6) + "," +
                       to_string_dec_int(alt) + "," +
                       to_string_dec_int(spd) + "," +
                       to_string_dec_uint(my_heading_) + "," +
                       to_string_dec_uint(sats) + "\r\n";
    f.write(line.data(), line.size());
}

void GpsLiveView::on_gps(const GPSPosDataMessage* msg) {
    if (!msg) return;
    if (msg->lat < -90.0f || msg->lat > 90.0f || msg->lon < -180.0f || msg->lon > 180.0f) return;

    if (has_my_fix_) {
        const float step_m = approx_dist_meters(my_lat_, my_lon_, msg->lat, msg->lon);
        if (step_m >= 3.0f && step_m < 50000.0f) {
            total_dist_m_ += static_cast<uint32_t>(step_m);
            if (!has_compass_) {
                my_heading_ = approx_bearing_deg(my_lat_, my_lon_, msg->lat, msg->lon);
                geomap.set_angle(my_heading_);
                geomap.update_my_orientation(my_heading_, false);
            }
        }
        const float trail_d = approx_dist_meters(last_trail_lat_, last_trail_lon_, msg->lat, msg->lon);
        if (trail_count_ == 0 || trail_d >= 15.0f) {
            trail_[trail_head_] = TrailPoint{true, msg->lat, msg->lon};
            trail_head_ = (trail_head_ + 1u) % MAX_TRAIL;
            if (trail_count_ < MAX_TRAIL) trail_count_++;
            last_trail_lat_ = msg->lat;
            last_trail_lon_ = msg->lon;
        }
    } else {
        trail_[0] = TrailPoint{true, msg->lat, msg->lon};
        trail_head_ = 1;
        trail_count_ = 1;
        last_trail_lat_ = msg->lat;
        last_trail_lon_ = msg->lon;
    }

    my_lat_ = msg->lat;
    my_lon_ = msg->lon;
    my_alt_ = msg->altitude;
    my_spd_kmh_ = msg->speed;
    my_sats_ = msg->satinuse;
    has_my_fix_ = true;
    fix_count_++;

    log_track_point(my_lat_, my_lon_, my_alt_, my_spd_kmh_, my_sats_);

    geomap.update_my_position(my_lat_, my_lon_, my_alt_);
    if (follow_me_) {
        geomap.set_manual_panning(false);
        geomap.move(my_lon_, my_lat_);
    }

    rebuild_map_markers();
    update_hud();
}

void GpsLiveView::on_orientation(const OrientationDataMessage* msg) {
    if (!msg) return;
    has_compass_ = true;
    my_heading_ = static_cast<uint16_t>(msg->angle % 360u);
    geomap.set_angle(my_heading_);
    geomap.update_my_orientation(my_heading_, true);
    update_hud();
}

void GpsLiveView::on_aprs_packet(const APRSPacketMessage* msg) {
    if (!msg || mode_ == GpsTrackMode::OWN_ONLY) return;
    aprs::APRSPacket pkt = msg->packet;
    float lat = 0.0f;
    float lon = 0.0f;
    std::string info = pkt.get_information_text_formatted();
    if (!parse_aprs_latlon(info, lat, lon)) return;
    if (lat == 0.0f && lon == 0.0f) return;

    std::string call = pkt.get_source_formatted();
    if (call.empty()) call = "TRK";
    if (call.size() > 10) call.resize(10);

    // Find existing slot by callsign or allocate/evict oldest
    int8_t slot = -1;
    for (size_t i = 0; i < MAX_TARGETS; ++i) {
        if (targets_[i].used && std::strncmp(targets_[i].callsign, call.c_str(), 11) == 0) {
            slot = static_cast<int8_t>(i);
            break;
        }
    }
    if (slot < 0) {
        for (size_t i = 0; i < MAX_TARGETS; ++i) {
            if (!targets_[i].used) {
                slot = static_cast<int8_t>(i);
                target_count_++;
                break;
            }
        }
    }
    if (slot < 0) {
        slot = static_cast<int8_t>(aprs_rx_count_ % MAX_TARGETS);
    }

    auto& ent = targets_[static_cast<size_t>(slot)];
    if (ent.used && approx_dist_meters(ent.lat, ent.lon, lat, lon) >= 5.0f) {
        ent.bearing = approx_bearing_deg(ent.lat, ent.lon, lat, lon);
    }
    ent.used = true;
    ent.lat = lat;
    ent.lon = lon;
    ent.hits++;
    std::memset(ent.callsign, 0, sizeof(ent.callsign));
    std::strncpy(ent.callsign, call.c_str(), sizeof(ent.callsign) - 1);

    focus_target_ = slot;
    aprs_rx_count_++;

    // If user has no own GPS fix yet, center map on first RF GPS target so they see it live
    if (!has_my_fix_ && follow_me_) {
        geomap.move(ent.lon, ent.lat);
    }

    rebuild_map_markers();
    update_hud();
}

void GpsLiveView::rebuild_map_markers() {
    geomap.clear_markers();

    // 1. Plot breadcrumb trail points (cyan dots)
    for (size_t i = 0; i < MAX_TRAIL; ++i) {
        if (!trail_[i].valid) continue;
        GeoMarker m{trail_[i].lat, trail_[i].lon, INVALID_ANGLE, ".", Color::cyan()};
        geomap.store_marker(m);
    }

    // 2. Plot live tracked RF GPS targets (red/magenta labeled pins)
    for (size_t i = 0; i < MAX_TARGETS; ++i) {
        if (!targets_[i].used) continue;
        const bool sel = (static_cast<int8_t>(i) == focus_target_);
        GeoMarker m{
            targets_[i].lat,
            targets_[i].lon,
            targets_[i].bearing,
            std::string(targets_[i].callsign),
            sel ? Color::red() : Color::magenta()};
        geomap.store_marker(m);
    }

    geomap.set_dirty();
}

void GpsLiveView::update_hud() {
    if (has_my_fix_) {
        txt_fix.set("GPS OK");
        txt_fix.set_style(Theme::getInstance()->fg_green);
        txt_sats.set("S:" + to_string_dec_uint(my_sats_));
        const int32_t mph = (my_spd_kmh_ * 62) / 100;
        txt_spd.set(to_string_dec_int(mph) + "mph");
        txt_hdg.set(to_string_dec_uint(my_heading_, 3, '0') + compass_dir(my_heading_)[0]);

        std::string c = "ME:" + to_string_decimal(my_lat_, 4) + "," +
                        to_string_decimal(my_lon_, 4) + " " +
                        to_string_dec_int(my_alt_) + "m";
        txt_coords.set(c);
        txt_coords.set_style(Theme::getInstance()->fg_green);
    } else {
        txt_fix.set("NO GPS");
        txt_fix.set_style(Theme::getInstance()->fg_yellow);
        txt_sats.set("S:--");
        txt_spd.set("0mph");
        txt_hdg.set("---");
        txt_coords.set(geomap.using_osm() ? ("HD STREET MAP Z" + to_string_dec_uint(geomap.osm_zoom()) + " | Plug GPS") : "TACTICAL RADAR | Sync /OSM/ Map");
        txt_coords.set_style(Theme::getInstance()->fg_light);
    }

    if (focus_target_ >= 0 && targets_[static_cast<size_t>(focus_target_)].used) {
        const auto& t = targets_[static_cast<size_t>(focus_target_)];
        std::string line = "TRK:" + std::string(t.callsign);
        if (has_my_fix_) {
            const float dm = approx_dist_meters(my_lat_, my_lon_, t.lat, t.lon);
            const uint16_t brg = approx_bearing_deg(my_lat_, my_lon_, t.lat, t.lon);
            const float mi = dm / 1609.34f;
            line += " " + to_string_decimal(mi, 1) + "mi " +
                    to_string_dec_uint(brg, 3, '0') + "d";
        } else {
            line += " " + to_string_decimal(t.lat, 3) + "," + to_string_decimal(t.lon, 3);
        }
        line += " (" + to_string_dec_uint(target_count_) + ")";
        txt_target.set(line);
        txt_target.set_style(Theme::getInstance()->fg_yellow);
    } else {
        std::string line = "Trail:" + to_string_dec_uint(trail_count_) +
                           " Radio Trackers: ON";
        if (mode_ != GpsTrackMode::OWN_ONLY) {
            line += "";
        }
        if (logging_) {
            line += " [LOG]";
        }
        txt_target.set(line);
        txt_target.set_style(Theme::getInstance()->fg_cyan);
    }
}

}  // namespace ui::external_app::gps_live
