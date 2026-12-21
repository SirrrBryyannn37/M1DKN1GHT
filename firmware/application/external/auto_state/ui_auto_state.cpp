#include "ui_auto_state.hpp"

#include "adsb.hpp"
#include "audio.hpp"
#include "file.hpp"
#include "file_path.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"
#include "ui_font_fixed_8x16.hpp"

#include <cmath>
#include <cstdio>

using namespace portapack;
using namespace ui;
using namespace adsb;

namespace ui::external_app::auto_state {

static constexpr int64_t kNoaaHz[7] = {
    162400000LL, 162425000LL, 162450000LL, 162475000LL,
    162500000LL, 162525000LL, 162550000LL};

static constexpr const char* kNoaaMhz[7] = {
    "162.400", "162.425", "162.450", "162.475", "162.500", "162.525", "162.550"};

// All 50 US States + DC (51 entries)
static constexpr UsStateInfo kStates[51] = {
    {"AL", "Alabama",        327,  -868, 1, 6},
    {"AK", "Alaska",         642, -1525, 1, 6},
    {"AZ", "Arizona",        340, -1111, 0, 6},
    {"AR", "Arkansas",       348,  -922, 0, 6},
    {"CA", "California",     368, -1194, 1, 0},
    {"CO", "Colorado",       391, -1054, 0, 6},
    {"CT", "Connecticut",    416,  -727, 1, 3},
    {"DE", "Delaware",       390,  -755, 1, 3},
    {"DC", "Washington DC",  389,  -770, 1, 2},
    {"FL", "Florida",        278,  -817, 1, 6},
    {"GA", "Georgia",        327,  -834, 1, 6},
    {"HI", "Hawaii",         208, -1563, 1, 6},
    {"ID", "Idaho",          441, -1147, 0, 6},
    {"IL", "Illinois",       406,  -894, 1, 6},
    {"IN", "Indiana",        403,  -861, 1, 6},
    {"IA", "Iowa",           419,  -931, 0, 6},
    {"KS", "Kansas",         385,  -984, 0, 6},
    {"KY", "Kentucky",       378,  -843, 0, 0},
    {"LA", "Louisiana",      309,  -919, 1, 6},
    {"ME", "Maine",          453,  -694, 1, 6},
    {"MD", "Maryland",       390,  -766, 1, 0},
    {"MA", "Massachusetts",  424,  -714, 1, 3},
    {"MI", "Michigan",       443,  -856, 1, 6},
    {"MN", "Minnesota",      464,  -946, 1, 6},
    {"MS", "Mississippi",    327,  -897, 1, 0},
    {"MO", "Missouri",       386,  -926, 0, 6},
    {"MT", "Montana",        469, -1104, 0, 6},
    {"NE", "Nebraska",       415,  -999, 0, 0},
    {"NV", "Nevada",         388, -1164, 0, 6},
    {"NH", "New Hampshire",  432,  -716, 1, 0},
    {"NJ", "New Jersey",     400,  -742, 1, 3},
    {"NM", "New Mexico",     345, -1059, 0, 0},
    {"NY", "New York",       429,  -755, 1, 6},
    {"NC", "North Carolina", 356,  -790, 1, 6},
    {"ND", "North Dakota",   475, -1005, 0, 0},
    {"OH", "Ohio",           404,  -829, 1, 6},
    {"OK", "Oklahoma",       355,  -975, 0, 0},
    {"OR", "Oregon",         438, -1206, 1, 6},
    {"PA", "Pennsylvania",   412,  -772, 1, 3},
    {"RI", "Rhode Island",   416,  -715, 1, 0},
    {"SC", "South Carolina", 338,  -812, 1, 0},
    {"SD", "South Dakota",   440, -1002, 0, 0},
    {"TN", "Tennessee",      355,  -866, 0, 6},
    {"TX", "Texas",          319,  -999, 1, 6},
    {"UT", "Utah",           393, -1111, 0, 6},
    {"VT", "Vermont",        446,  -726, 0, 0},
    {"VA", "Virginia",       374,  -787, 1, 3},
    {"WA", "Washington",     478, -1207, 1, 6},
    {"WV", "West Virginia",  386,  -805, 0, 0},
    {"WI", "Wisconsin",      438,  -888, 1, 0},
    {"WY", "Wyoming",        431, -1076, 0, 6},
};

void AutoStateCanvas::set_data(uint8_t state_idx, const char* source_str, DetectStage stage,
                               uint8_t stage_sec, float det_lat, float det_lon, bool has_pos,
                               uint8_t best_noaa_idx, uint8_t best_noaa_pct,
                               uint16_t adsb_seen, uint16_t aprs_seen, bool applied) {
    state_idx_ = state_idx % 51u;
    source_str_ = source_str;
    stage_ = stage;
    stage_sec_ = stage_sec;
    det_lat_ = det_lat;
    det_lon_ = det_lon;
    has_pos_ = has_pos;
    best_noaa_idx_ = best_noaa_idx % 7u;
    best_noaa_pct_ = best_noaa_pct;
    adsb_seen_ = adsb_seen;
    aprs_seen_ = aprs_seen;
    applied_ = applied;
    set_dirty();
}

void AutoStateCanvas::paint(Painter& painter) {
    const auto r = screen_rect();
    const Color bg{10, 10, 12};
    const Color gold{92, 212, 255};
    const Color amber{232, 128, 0};
    const Color grn{0, 224, 128};
    const auto& st = kStates[state_idx_];

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, amber);

    // Header
    Color hbg = applied_ ? Color{12, 48, 24} : Color{10, 24, 54};
    painter.fill_rectangle({r.left() + 1, r.top() + 1, r.width() - 2, 22}, hbg);
    painter.draw_string({static_cast<Coord>(r.left() + 6), static_cast<Coord>(r.top() + 7)},
                        ui::font::fixed_5x8, applied_ ? grn : gold, hbg,
                        applied_ ? "[L] STATE SETTINGS APPLIED!" : "[L] AUTO-DETECTING US STATE...");

    // Big State Card
    painter.fill_rectangle({r.left() + 8, r.top() + 30, r.width() - 16, 56}, Color{18, 18, 22});
    painter.draw_rectangle({r.left() + 8, r.top() + 30, r.width() - 16, 56}, applied_ ? grn : gold);

    char title_buf[28];
    std::snprintf(title_buf, sizeof(title_buf), "%s - %s", st.code, st.name);
    painter.draw_string({static_cast<Coord>(r.left() + 14), static_cast<Coord>(r.top() + 38)},
                        ui::font::fixed_8x16, gold, Color{18, 18, 22}, title_buf);

    painter.draw_string({static_cast<Coord>(r.left() + 14), static_cast<Coord>(r.top() + 60)},
                        ui::font::fixed_5x8, Color::cyan(), Color{18, 18, 22}, source_str_);

    char pbuf[34];
    if (has_pos_) {
        std::snprintf(pbuf, sizeof(pbuf), "FIX: %.3f, %.3f  [50-STATE]",
                      static_cast<double>(det_lat_), static_cast<double>(det_lon_));
    } else {
        std::snprintf(pbuf, sizeof(pbuf), "CTR: %.1f, %.1f (Wheel=Pick)",
                      static_cast<double>(st.lat10) / 10.0, static_cast<double>(st.lon10) / 10.0);
    }
    painter.draw_string({static_cast<Coord>(r.left() + 14), static_cast<Coord>(r.top() + 72)},
                        ui::font::fixed_5x8, Color::light_grey(), Color{18, 18, 22}, pbuf);

    // Auto-Detection Pipeline Status
    painter.draw_string({static_cast<Coord>(r.left() + 8), static_cast<Coord>(r.top() + 94)},
                        ui::font::fixed_5x8, gold, bg, "LIVE AUTO-DISCOVERY SOURCES:");

    char l1[44], l2[44], l3[44];
    std::snprintf(l1, sizeof(l1), "1. NOAA WX:  Ch%u %sM (%u%%)",
                  static_cast<unsigned>(best_noaa_idx_ + 1), kNoaaMhz[best_noaa_idx_],
                  static_cast<unsigned>(best_noaa_pct_));
    std::snprintf(l2, sizeof(l2), "2. AIR ADSB: %u frames (1090M)", static_cast<unsigned>(adsb_seen_));
    std::snprintf(l3, sizeof(l3), "3. APRS/GPS: %u pkts  (%s)", static_cast<unsigned>(aprs_seen_),
                  has_pos_ ? "LOCKED" : "LISTENING");

    painter.draw_string({static_cast<Coord>(r.left() + 10), static_cast<Coord>(r.top() + 108)},
                        ui::font::fixed_5x8, (stage_ == DetectStage::NOAA_SWEEP) ? gold : grn, bg, l1);
    painter.draw_string({static_cast<Coord>(r.left() + 10), static_cast<Coord>(r.top() + 122)},
                        ui::font::fixed_5x8, (stage_ == DetectStage::ADSB_LISTEN) ? gold : Color::cyan(), bg, l2);
    painter.draw_string({static_cast<Coord>(r.left() + 10), static_cast<Coord>(r.top() + 136)},
                        ui::font::fixed_5x8, (stage_ == DetectStage::APRS_LISTEN) ? gold : Color::cyan(), bg, l3);

    // Auto-Adjusted Settings Box
    painter.fill_rectangle({r.left() + 8, r.top() + 154, r.width() - 16, 76}, Color{16, 18, 20});
    painter.draw_rectangle({r.left() + 8, r.top() + 154, r.width() - 16, 76}, Color{60, 80, 60});
    painter.draw_string({static_cast<Coord>(r.left() + 14), static_cast<Coord>(r.top() + 160)},
                        ui::font::fixed_5x8, grn, Color{16, 18, 20}, "AUTO-CONFIGURED ON SD:");

    char s1[34], s2[34], s3[34];
    std::snprintf(s1, sizeof(s1), "Maps Home: %s  NOAA: %sM", st.code, kNoaaMhz[best_noaa_idx_]);
    std::snprintf(s2, sizeof(s2), "Marine VHF: %-3s  US TPMS: 315M", st.coastal ? "ON" : "OFF");
    std::snprintf(s3, sizeof(s3), "US BandGuard ON | /GPS/HOME.TXT");
    painter.draw_string({static_cast<Coord>(r.left() + 14), static_cast<Coord>(r.top() + 176)},
                        ui::font::fixed_5x8, Color::white(), Color{16, 18, 20}, s1);
    painter.draw_string({static_cast<Coord>(r.left() + 14), static_cast<Coord>(r.top() + 192)},
                        ui::font::fixed_5x8, Color::white(), Color{16, 18, 20}, s2);
    painter.draw_string({static_cast<Coord>(r.left() + 14), static_cast<Coord>(r.top() + 208)},
                        ui::font::fixed_5x8, amber, Color{16, 18, 20}, s3);

    // Animated kinetic scanning progress bar + tactical corner brackets on State Card
    const int16_t cx = static_cast<int16_t>(r.left() + 8 + ((stage_sec_ * 29) % 180));
    painter.fill_rectangle({r.left() + 8, r.top() + 234, 224, 3}, Color{26, 22, 16});
    painter.fill_rectangle({cx, r.top() + 234, 44, 3}, applied_ ? grn : gold);
    painter.fill_rectangle({r.left() + 8, r.top() + 30, 8, 2}, gold);
    painter.fill_rectangle({r.right() - 16, r.top() + 30, 8, 2}, gold);
    painter.fill_rectangle({r.left() + 8, r.top() + 84, 8, 2}, gold);
    painter.fill_rectangle({r.right() - 16, r.top() + 84, 8, 2}, gold);
    painter.draw_string({static_cast<Coord>(r.left() + 8), static_cast<Coord>(r.top() + 242)},
                        ui::font::fixed_5x8, Color::light_grey(), bg, "Wheel/<ST/ST>=Pick | AUTO=Re-Scan");
}

uint8_t AutoStateView::nearest_state(float lat, float lon) {
    uint8_t best = 30;
    float best_d2 = 1e9f;
    for (uint8_t i = 0; i < 51; ++i) {
        const float slat = static_cast<float>(kStates[i].lat10) * 0.1f;
        const float slon = static_cast<float>(kStates[i].lon10) * 0.1f;
        const float dlat = lat - slat;
        const float dlon = (lon - slon) * 0.78f;
        const float d2 = dlat * dlat + dlon * dlon;
        if (d2 < best_d2) {
            best_d2 = d2;
            best = i;
        }
    }
    return best;
}

bool AutoStateView::parse_aprs_ll(const std::string& info, float& out_lat, float& out_lon) {
    if (info.size() < 19) return false;
    const char dti = info[0];
    size_t st = (dti == '/' || dti == '@') ? 8 : 1;
    if (dti != '!' && dti != '=' && dti != '/' && dti != '@') return false;
    if (st + 18 > info.size()) return false;
    auto dig = [](char c) { return c >= '0' && c <= '9'; };
    if (dig(info[st]) && dig(info[st + 1]) && info[st + 4] == '.' &&
        (info[st + 7] == 'N' || info[st + 7] == 'S') &&
        dig(info[st + 9]) && info[st + 14] == '.' &&
        (info[st + 17] == 'E' || info[st + 17] == 'W')) {
        auto d2 = [&](size_t i) { return (info[i] - '0') * 10 + (info[i + 1] - '0'); };
        float lat = static_cast<float>(d2(st)) +
                    (static_cast<float>(d2(st + 2)) + static_cast<float>(d2(st + 5)) * 0.01f) / 60.0f;
        if (info[st + 7] == 'S') lat = -lat;
        float lon = static_cast<float>((info[st + 9] - '0') * 100 + d2(st + 10)) +
                    (static_cast<float>(d2(st + 12)) + static_cast<float>(d2(st + 15)) * 0.01f) / 60.0f;
        if (info[st + 17] == 'W') lon = -lon;
        if (lat >= 18.0f && lat <= 72.0f && lon >= -170.0f && lon <= -64.0f) {
            out_lat = lat;
            out_lon = lon;
            return true;
        }
    }
    return false;
}

AutoStateView::AutoStateView(NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_auto, &btn_apply, &btn_prev, &btn_next});

    btn_auto.on_select = [this](Button&) { start_auto(); };
    btn_apply.on_select = [this](Button&) { apply_state_settings(); };
    btn_prev.on_select = [this](Button&) {
        state_idx_ = (state_idx_ == 0) ? 50 : static_cast<uint8_t>(state_idx_ - 1);
        det_lat_ = static_cast<float>(kStates[state_idx_].lat10) * 0.1f;
        det_lon_ = static_cast<float>(kStates[state_idx_].lon10) * 0.1f;
        best_noaa_idx_ = kStates[state_idx_].noaa_idx;
        source_str_ = "MANUAL STATE SELECT";
        applied_ = false;
        refresh_ui();
    };
    btn_next.on_select = [this](Button&) {
        state_idx_ = static_cast<uint8_t>((state_idx_ + 1) % 51);
        det_lat_ = static_cast<float>(kStates[state_idx_].lat10) * 0.1f;
        det_lon_ = static_cast<float>(kStates[state_idx_].lon10) * 0.1f;
        best_noaa_idx_ = kStates[state_idx_].noaa_idx;
        source_str_ = "MANUAL STATE SELECT";
        applied_ = false;
        refresh_ui();
    };

    sig_tick_ = rtc_time::signal_tick_second += [this]() { this->on_tick_second(); };
    start_auto();
}

AutoStateView::~AutoStateView() {
    rtc_time::signal_tick_second -= sig_tick_;
    stop_rf();
}

void AutoStateView::focus() { btn_auto.focus(); }

bool AutoStateView::on_encoder(const EncoderEvent delta) {
    if (delta > 0) state_idx_ = static_cast<uint8_t>((state_idx_ + 1) % 51);
    else state_idx_ = (state_idx_ == 0) ? 50 : static_cast<uint8_t>(state_idx_ - 1);
    det_lat_ = static_cast<float>(kStates[state_idx_].lat10) * 0.1f;
    det_lon_ = static_cast<float>(kStates[state_idx_].lon10) * 0.1f;
    best_noaa_idx_ = kStates[state_idx_].noaa_idx;
    source_str_ = "MANUAL STATE SELECT";
    applied_ = false;
    refresh_ui();
    return true;
}

void AutoStateView::stop_rf() {
    if (rf_running_) {
        baseband::spectrum_streaming_stop();
        receiver_model.disable();
        audio::output::stop();
        baseband::shutdown();
        rf_running_ = false;
    }
}

void AutoStateView::start_auto() {
    has_pos_ = false;
    applied_ = false;
    adsb_seen_ = 0;
    aprs_seen_ = 0;
    best_noaa_pct_ = 0;
    noaa_ch_ = 0;
    noaa_dwell_ = 0;
    for (auto& p : planes_) p = PlaneSlot{};
    source_str_ = "STAGE 1: SCANNING 7 NOAA WX";
    enter_stage(DetectStage::NOAA_SWEEP);
}

void AutoStateView::enter_stage(DetectStage st) {
    stop_rf();
    stage_ = st;
    stage_sec_ = 0;

    if (st == DetectStage::NOAA_SWEEP) {
        baseband::run_image(portapack::spi_flash::image_tag_capture);
        receiver_model.set_sampling_rate(3072000);
        receiver_model.set_baseband_bandwidth(1750000);
        receiver_model.set_lna(32);
        receiver_model.set_vga(28);
        receiver_model.set_rf_amp(false);
        receiver_model.set_target_frequency(kNoaaHz[0]);
        receiver_model.enable();
        baseband::spectrum_streaming_start();
        rf_running_ = true;
    } else if (st == DetectStage::ADSB_LISTEN) {
        source_str_ = "STAGE 2: OVERHEAD PLANES 1090M";
        baseband::run_image(portapack::spi_flash::image_tag_adsb_rx);
        receiver_model.set_sampling_rate(2000000);
        receiver_model.set_baseband_bandwidth(2500000);
        receiver_model.set_lna(40);
        receiver_model.set_vga(36);
        receiver_model.set_rf_amp(false);
        receiver_model.set_target_frequency(1090000000LL);
        receiver_model.enable();
        baseband::set_adsb();
        rf_running_ = true;
    } else if (st == DetectStage::APRS_LISTEN) {
        source_str_ = "STAGE 3: APRS 144.39M / GPS";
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
        rf_running_ = true;
    } else {
        apply_state_settings();
    }
    refresh_ui();
}

void AutoStateView::on_tick_second() {
    stage_sec_++;
    if (stage_ == DetectStage::NOAA_SWEEP && stage_sec_ >= 4) {
        enter_stage(DetectStage::ADSB_LISTEN);
    } else if (stage_ == DetectStage::ADSB_LISTEN && stage_sec_ >= 8) {
        enter_stage(has_pos_ ? DetectStage::DONE : DetectStage::APRS_LISTEN);
    } else if (stage_ == DetectStage::APRS_LISTEN && stage_sec_ >= 6) {
        if (!has_pos_) source_str_ = "NO RF FIX (AUTO APPLIED DEF)";
        enter_stage(DetectStage::DONE);
    }
    refresh_ui();
}

void AutoStateView::on_spectrum(const ChannelSpectrum* sp) {
    if (!sp || stage_ != DetectStage::NOAA_SWEEP) return;
    if (++noaa_dwell_ < 3) return;
    uint8_t mx = 0;
    for (size_t i = 104; i < 152; ++i) {
        if (i >= 125 && i <= 131) continue;
        if (sp->db[i] > mx) mx = sp->db[i];
    }
    int32_t pct = (static_cast<int32_t>(mx) - 45) * 100 / 135;
    if (pct < 2) pct = 2;
    if (pct > 99) pct = 99;
    if (pct > best_noaa_pct_) {
        best_noaa_pct_ = static_cast<uint8_t>(pct);
        best_noaa_idx_ = noaa_ch_;
    }
    noaa_ch_ = static_cast<uint8_t>((noaa_ch_ + 1) % 7);
    noaa_dwell_ = 0;
    receiver_model.set_target_frequency(kNoaaHz[noaa_ch_]);
    refresh_ui();
}

void AutoStateView::lock_position(float lat, float lon, const char* src) {
    det_lat_ = lat;
    det_lon_ = lon;
    has_pos_ = true;
    state_idx_ = nearest_state(lat, lon);
    source_str_ = src;
    apply_state_settings();
    refresh_ui();
}

void AutoStateView::on_gps(const GPSPosDataMessage* msg) {
    if (!msg) return;
    if (msg->lat < 18.0f || msg->lat > 72.0f || msg->lon < -170.0f || msg->lon > -64.0f) return;
    lock_position(msg->lat, msg->lon, "AUTO-LOCKED VIA LIVE GPS!");
}

void AutoStateView::on_adsb(const ADSBFrameMessage* msg) {
    if (!msg || stage_ != DetectStage::ADSB_LISTEN) return;
    auto frame = msg->frame;
    if (frame.check_CRC() != 0) return;
    adsb_seen_++;
    if (frame.get_DF() != DF_ADSB) return;
    uint8_t tc = frame.get_msg_type();
    if (!((tc >= 9 && tc <= 18) || (tc >= 20 && tc <= 22))) return;

    uint32_t icao = frame.get_ICAO_address();
    PlaneSlot* slot = nullptr;
    for (auto& p : planes_) {
        if (p.icao == icao || p.icao == 0) { slot = &p; slot->icao = icao; break; }
    }
    if (!slot) slot = &planes_[adsb_seen_ % planes_.size()];

    rtc::RTC dt;
    rtcGetTime(&RTCD1, &dt);
    frame.set_rx_timestamp(dt.minute() * 60 + dt.second());
    if ((frame.get_raw_data()[6] & 4) == 0) slot->even = frame;
    else slot->odd = frame;

    if (!slot->even.empty() && !slot->odd.empty()) {
        auto pos = decode_frame_pos(slot->even, slot->odd);
        if (pos.pos_valid && pos.latitude >= 18.0f && pos.latitude <= 72.0f &&
            pos.longitude >= -170.0f && pos.longitude <= -64.0f) {
            lock_position(pos.latitude, pos.longitude, "AUTO-LOCKED VIA OVERHEAD AIR!");
            enter_stage(DetectStage::DONE);
        }
    }
    refresh_ui();
}

void AutoStateView::on_aprs(const APRSPacketMessage* msg) {
    if (!msg) return;
    aprs::APRSPacket pkt = msg->packet;
    float lat = 0.0f, lon = 0.0f;
    if (!parse_aprs_ll(pkt.get_information_text_formatted(), lat, lon)) return;
    aprs_seen_++;
    lock_position(lat, lon, "AUTO-LOCKED VIA 144.39M APRS!");
    enter_stage(DetectStage::DONE);
}

void AutoStateView::apply_state_settings() {
    const auto& st = kStates[state_idx_];
    ensure_directory(gps_dir);
    ensure_directory(u"/GEO_RF");
    ensure_directory(freqman_dir);

    // 1. Save /GPS/HOME.TXT so GPS Live & Sensor Map auto-center on detected state!
    {
        File f;
        auto p = gps_dir / u"HOME.TXT";
        delete_file(p);
        if (!f.create(p).is_valid()) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%.4f,%.4f,%s,%s",
                          static_cast<double>(det_lat_), static_cast<double>(det_lon_), st.code, st.name);
            f.write_line(buf);
        }
    }

    // 2. Save /GEO_RF/ACTIVE_STATE.TXT
    {
        File f;
        std::filesystem::path p = u"/GEO_RF/ACTIVE_STATE.TXT";
        delete_file(p);
        if (!f.create(p).is_valid()) {
            char b1[48], b2[48];
            std::snprintf(b1, sizeof(b1), "STATE=%s (%s)", st.code, st.name);
            std::snprintf(b2, sizeof(b2), "NOAA_HZ=%lld\nCOASTAL=%u\nREGION=US_FCC",
                          static_cast<long long>(kNoaaHz[best_noaa_idx_]), static_cast<unsigned>(st.coastal));
            f.write_line(b1);
            f.write_line(b2);
        }
    }

    // 3. Auto-generate state-tailored /FREQMAN/GEO_ACTIVE.TXT
    {
        File f;
        auto p = freqman_dir / u"GEO_ACTIVE.TXT";
        delete_file(p);
        if (!f.create(p).is_valid()) {
            char ln[64];
            std::snprintf(ln, sizeof(ln), "f=%lld,d=%s NOAA WX",
                          static_cast<long long>(kNoaaHz[best_noaa_idx_]), st.code);
            f.write_line(ln);
            if (st.coastal) {
                f.write_line("f=156800000,d=Marine Ch16 Coast Guard");
                f.write_line("f=161975000,d=Marine AIS Ship Radar");
            }
            f.write_line("f=144390000,d=US APRS GPS Trackers");
            f.write_line("f=121500000,d=Aviation Guard AM");
            f.write_line("f=154570000,d=MURS Retail Security");
            f.write_line("f=462562500,d=FRS GMRS Walkie Ch1");
            f.write_line("f=315000000,d=US Car Fob & TPMS");
            f.write_line("f=915000000,d=US UHF RFID & Toll");
        }
    }

    applied_ = true;
    refresh_ui();
}

void AutoStateView::refresh_ui() {
    canvas.set_data(state_idx_, source_str_, stage_, stage_sec_,
                    det_lat_, det_lon_, has_pos_, best_noaa_idx_, best_noaa_pct_,
                    adsb_seen_, aprs_seen_, applied_);
}

}  // namespace ui::external_app::auto_state
