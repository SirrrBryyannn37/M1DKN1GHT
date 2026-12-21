/*
 * ARMED-GHOST-v8 SkyRadar — Live 2D Aviation Radar Scope Implementation
 */
#include "ui_sky_radar.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "portapack.hpp"
#include "portapack_persistent_memory.hpp"
#include "rtc_time.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cmath>
#include <cstring>

using namespace portapack;
using namespace adsb;

namespace ui::external_app::sky_radar {

// Fixed-point sin/cos table scaled by 1000 for 0..350 deg (10-deg steps; 0 = North)
static constexpr int16_t kSin10[36] = {
    0, 174, 342, 500, 643, 766, 866, 940, 985,
    1000, 985, 940, 866, 766, 643, 500, 342, 174,
    0, -174, -342, -500, -643, -766, -866, -940, -985,
    -1000, -985, -940, -866, -766, -643, -500, -342, -174
};
static constexpr int16_t kCos10[36] = {
    1000, 985, 940, 866, 766, 643, 500, 342, 174,
    0, -174, -342, -500, -643, -766, -866, -940, -985,
    -1000, -985, -940, -866, -766, -643, -500, -342, -174,
    0, 174, 342, 500, 643, 766, 866, 940, 985
};

static constexpr uint16_t kRangeTable[4] = {25, 50, 100, 200};

static void draw_seg(ui::Painter& painter, int16_t x0, int16_t y0, int16_t x1, int16_t y1, ui::Color col) {
    int16_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int16_t dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx - dy;
    for (int i = 0; i < 200; ++i) {
        painter.fill_rectangle({x0, y0, 1, 1}, col);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = static_cast<int16_t>(err * 2);
        if (e2 > -dy) { err = static_cast<int16_t>(err - dy); x0 = static_cast<int16_t>(x0 + sx); }
        if (e2 < dx)  { err = static_cast<int16_t>(err + dx); y0 = static_cast<int16_t>(y0 + sy); }
    }
}

static void draw_circle(ui::Painter& painter, int16_t cx, int16_t cy, int16_t r, ui::Color col) {
    for (size_t i = 0; i < 36; ++i) {
        size_t j = (i + 1) % 36;
        int16_t x0 = static_cast<int16_t>(cx + (r * kSin10[i]) / 1000);
        int16_t y0 = static_cast<int16_t>(cy - (r * kCos10[i]) / 1000);
        int16_t x1 = static_cast<int16_t>(cx + (r * kSin10[j]) / 1000);
        int16_t y1 = static_cast<int16_t>(cy - (r * kCos10[j]) / 1000);
        draw_seg(painter, x0, y0, x1, y1, col);
    }
}

static ui::Color color_for_altitude(int32_t alt_ft) {
    if (alt_ft <= 5000) return ui::Color(92, 212, 255);
    if (alt_ft <= 20000) return ui::Color::green();
    if (alt_ft <= 34000) return ui::Color::cyan();
    return ui::Color::magenta();
}

std::string SkyTrack::label() const {
    if (callsign[0] != '\0') {
        std::string s(callsign);
        while (!s.empty() && s.back() == ' ') s.pop_back();
        if (!s.empty()) return s;
    }
    return to_string_hex(icao, 6);
}

int32_t SkyTrack::ground_speed() const {
    if (!vel.valid) return 0;
    if (vel.type == SPD_IAS && pos.alt_valid) {
        return vel.speed + (pos.altitude * 2 * vel.speed) / 100000;
    }
    return vel.speed;
}

/* SkyScopeCanvas ********************************************************/

void SkyScopeCanvas::set_state(const std::array<SkyTrack, MAX_TRACKS>* tracks,
                               size_t selected_idx,
                               uint16_t range_nm,
                               uint16_t sweep_idx,
                               float home_lat,
                               float home_lon) {
    tracks_ = tracks;
    selected_idx_ = selected_idx;
    range_nm_ = range_nm;
    sweep_idx_ = sweep_idx % 36;
    home_lat_ = home_lat;
    home_lon_ = home_lon;
    set_dirty();
}

void SkyScopeCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(3, 12, 6);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, ui::Color(232, 128, 0));

    const int16_t cx = static_cast<int16_t>(r.left() + r.width() / 2);
    const int16_t cy = static_cast<int16_t>(r.top() + r.height() / 2);
    const int16_t max_r = 86;

    // Concentric range rings & compass axes
    draw_circle(painter, cx, cy, 29, ui::Color(24, 62, 136));
    draw_circle(painter, cx, cy, 58, ui::Color(24, 62, 136));
    draw_circle(painter, cx, cy, max_r, ui::Color(28, 136, 255));
    painter.draw_hline({static_cast<ui::Coord>(cx - max_r), cy}, max_r * 2 + 1, ui::Color(14, 34, 74));
    painter.draw_vline({cx, static_cast<ui::Coord>(cy - max_r)}, max_r * 2 + 1, ui::Color(14, 34, 74));

    // Compass labels & corner range tag
    painter.draw_string({static_cast<ui::Coord>(cx - 2), static_cast<ui::Coord>(r.top() + 2)},
                        ui::font::fixed_5x8, ui::Color(92, 212, 255), bg, "N");
    painter.draw_string({static_cast<ui::Coord>(cx - 2), static_cast<ui::Coord>(r.bottom() - 10)},
                        ui::font::fixed_5x8, ui::Color(92, 212, 255), bg, "S");
    painter.draw_string({static_cast<ui::Coord>(cx + max_r + 4), static_cast<ui::Coord>(cy - 4)},
                        ui::font::fixed_5x8, ui::Color(92, 212, 255), bg, "E");
    painter.draw_string({static_cast<ui::Coord>(cx - max_r - 9), static_cast<ui::Coord>(cy - 4)},
                        ui::font::fixed_5x8, ui::Color(92, 212, 255), bg, "W");
    painter.draw_string({static_cast<ui::Coord>(r.left() + 3), static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, ui::Color(92, 212, 255), bg,
                        to_string_dec_uint(range_nm_) + "NM");

    // Rotating phosphor sweep beam + faded afterglow ray
    size_t trail1 = (sweep_idx_ + 35) % 36;
    size_t trail2 = (sweep_idx_ + 34) % 36;
    draw_seg(painter, cx, cy,
             static_cast<int16_t>(cx + (max_r * kSin10[trail2]) / 1000),
             static_cast<int16_t>(cy - (max_r * kCos10[trail2]) / 1000),
             ui::Color(24, 62, 136));
    draw_seg(painter, cx, cy,
             static_cast<int16_t>(cx + (max_r * kSin10[trail1]) / 1000),
             static_cast<int16_t>(cy - (max_r * kCos10[trail1]) / 1000),
             ui::Color(28, 96, 204));
    draw_seg(painter, cx, cy,
             static_cast<int16_t>(cx + (max_r * kSin10[sweep_idx_]) / 1000),
             static_cast<int16_t>(cy - (max_r * kCos10[sweep_idx_]) / 1000),
             ui::Color(92, 212, 255));

    // Center home crosshair
    painter.fill_rectangle({static_cast<ui::Coord>(cx - 2), static_cast<ui::Coord>(cy - 2), 5, 5}, ui::Color::white());

    if (!tracks_) return;

    // Cosine correction for longitude at current latitude (~0.766 at 40N)
    const float cos_lat = std::cos(home_lat_ * 0.01745329f);
    const float px_per_nm = static_cast<float>(max_r) / static_cast<float>(range_nm_);

    size_t unpos_idx = 0;
    for (size_t i = 0; i < MAX_TRACKS; ++i) {
        const auto& tr = (*tracks_)[i];
        if (!tr.used) continue;

        ui::Color col = color_for_altitude(tr.pos.altitude);
        if (tr.age > 35) col = ui::Color(90, 90, 90);

        if (tr.pos.pos_valid) {
            float d_north_nm = (tr.pos.latitude - home_lat_) * 60.0f;
            float d_east_nm = (tr.pos.longitude - home_lon_) * 60.0f * cos_lat;

            int16_t px = static_cast<int16_t>(cx + static_cast<int32_t>(d_east_nm * px_per_nm));
            int16_t py = static_cast<int16_t>(cy - static_cast<int32_t>(d_north_nm * px_per_nm));

            // Clamp distant targets to outer ring edge so they stay visible
            int32_t dx = px - cx;
            int32_t dy = py - cy;
            if (dx * dx + dy * dy > static_cast<int32_t>(max_r) * max_r) {
                float dist = std::sqrt(static_cast<float>(dx * dx + dy * dy));
                if (dist > 1.0f) {
                    px = static_cast<int16_t>(cx + (dx * (max_r - 2)) / static_cast<int32_t>(dist));
                    py = static_cast<int16_t>(cy + (dy * (max_r - 2)) / static_cast<int32_t>(dist));
                }
            }

            // Draw heading vector arrow if velocity frame received
            if (tr.vel.valid && tr.vel.heading < 360) {
                size_t h_idx = ((tr.vel.heading + 5) / 10) % 36;
                int16_t vx = static_cast<int16_t>(px + (12 * kSin10[h_idx]) / 1000);
                int16_t vy = static_cast<int16_t>(py - (12 * kCos10[h_idx]) / 1000);
                draw_seg(painter, px, py, vx, vy, col);
            }

            // Aircraft blip diamond (5x5)
            painter.fill_rectangle({static_cast<ui::Coord>(px - 2), static_cast<ui::Coord>(py - 2), 5, 5}, col);

            // Selection target reticle
            if (i == selected_idx_) {
                painter.draw_rectangle({static_cast<ui::Coord>(px - 5), static_cast<ui::Coord>(py - 5), 11, 11}, ui::Color::white());
            }

            // Miniature callsign tag (keep inside canvas bounds)
            std::string tag = tr.label();
            if (tag.size() > 6) tag.resize(6);
            int16_t tx = static_cast<int16_t>(px + 5);
            int16_t ty = static_cast<int16_t>(py - 4);
            if (tx + static_cast<int16_t>(tag.size() * 5) > r.right() - 2) {
                tx = static_cast<int16_t>(px - static_cast<int16_t>(tag.size() * 5) - 5);
            }
            if (ty < r.top() + 2) ty = static_cast<int16_t>(r.top() + 2);
            if (ty > r.bottom() - 10) ty = static_cast<int16_t>(r.bottom() - 10);
            painter.draw_string({tx, ty}, ui::font::fixed_5x8,
                                (i == selected_idx_) ? ui::Color::white() : col,
                                bg, tag);
        } else {
            // Aircraft heard (ICAO/alt only, awaiting Even+Odd CPR fix): plot amber outer ping dot
            size_t slot_deg = (unpos_idx * 3 + 1) % 36;
            unpos_idx++;
            int16_t px = static_cast<int16_t>(cx + ((max_r - 3) * kSin10[slot_deg]) / 1000);
            int16_t py = static_cast<int16_t>(cy - ((max_r - 3) * kCos10[slot_deg]) / 1000);
            painter.fill_rectangle({static_cast<ui::Coord>(px - 1), static_cast<ui::Coord>(py - 1), 3, 3},
                                   (i == selected_idx_) ? ui::Color::white() : ui::Color(92, 212, 255));
        }
    }
}

/* SkyRadarView **********************************************************/

SkyRadarView::SkyRadarView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_adsb_rx);

    add_children({
        &labels_top,
        &field_lna,
        &field_vga,
        &field_rf_amp,
        &rssi,
        &dot_rx,
        &dot_ok,
        &field_volume,
        &scope,
        &txt_target,
        &txt_kinematics,
        &txt_summary,
        &btn_range,
        &btn_next,
        &btn_map,
        &btn_clear,
    });

    txt_target.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_kinematics.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_summary.set_style(ui::Theme::getInstance()->fg_green);

    btn_range.on_select = [this](ui::Button&) { cycle_range(); };
    btn_next.on_select = [this](ui::Button&) { select_next(1); };
    btn_map.on_select = [this](ui::Button&) { open_world_map(); };
    btn_clear.on_select = [this](ui::Button&) { clear_tracks(); };

    signal_token_tick_second_ = rtc_time::signal_tick_second += [this]() {
        on_tick_second();
    };

    if (!settings_.loaded()) {
        field_rf_amp.set_value(1);  // +14 dB essential for 1090 MHz ADS-B
    }

    receiver_model.enable();
    baseband::set_adsb();

    if (portapack::persistent_memory::beep_on_packets()) {
        audio::set_rate(audio::Rate::Hz_24000);
        audio::output::start();
    }

    scope.set_state(&tracks_, selected_idx_, kRangeTable[range_idx_], sweep_idx_, home_lat_, home_lon_);
    update_telemetry_text();
}

SkyRadarView::~SkyRadarView() {
    rtc_time::signal_tick_second -= signal_token_tick_second_;
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void SkyRadarView::focus() {
    btn_next.focus();
}

bool SkyRadarView::on_encoder(const ui::EncoderEvent delta) {
    select_next(delta > 0 ? 1 : -1);
    return true;
}

ui::Color SkyRadarView::alt_color(int32_t alt_ft) const {
    return color_for_altitude(alt_ft);
}

SkyTrack* SkyRadarView::find_or_alloc_track(uint32_t icao) {
    SkyTrack* free_slot = nullptr;
    SkyTrack* oldest_slot = &tracks_[0];
    for (auto& tr : tracks_) {
        if (tr.used && tr.icao == icao) return &tr;
        if (!tr.used && !free_slot) free_slot = &tr;
        if (tr.used && tr.age > oldest_slot->age) oldest_slot = &tr;
    }
    SkyTrack* target = free_slot ? free_slot : oldest_slot;
    *target = SkyTrack{};
    target->used = true;
    target->icao = icao;
    return target;
}

void SkyRadarView::on_gps(const GPSPosDataMessage* msg) {
    home_lat_ = msg->lat;
    home_lon_ = msg->lon;
    has_gps_fix_ = true;
    if (geomap_view_) {
        geomap_view_->update_my_position(msg->lat, msg->lon, msg->altitude);
    }
}

void SkyRadarView::on_frame(const ADSBFrameMessage* message) {
    auto frame = message->frame;
    dot_rx.toggle();

    uint32_t icao = 0;
    uint32_t crc = frame.check_CRC();
    if (crc != 0) {
        bool known = false;
        for (const auto& tr : tracks_) {
            if (tr.used && tr.icao == crc) {
                icao = crc;
                known = true;
                break;
            }
        }
        if (!known) return;
    } else {
        icao = frame.get_ICAO_address();
        if (icao == 0) return;
    }

    dot_ok.toggle();
    total_frames_++;

    rtc::RTC dt;
    rtcGetTime(&RTCD1, &dt);
    frame.set_rx_timestamp(dt.minute() * 60 + dt.second());

    SkyTrack* tr = find_or_alloc_track(icao);
    tr->hits++;
    tr->age = 0;
    tr->amp = (tr->hits == 1) ? message->amp : ((tr->amp * 15) + message->amp) >> 4;

    if (portapack::persistent_memory::beep_on_packets()) {
        baseband::request_audio_beep(1200, 24000, 45);
    }

    uint8_t df = frame.get_DF();
    uint8_t* raw = frame.get_raw_data();

    if (df == DF_ADSB) {
        uint8_t tc = frame.get_msg_type();
        uint8_t sub = frame.get_msg_sub();
        if (tc >= 1 && tc <= 4) {
            std::string cs = decode_frame_id(frame);
            std::strncpy(tr->callsign, cs.c_str(), 9);
            tr->callsign[9] = '\0';
        } else if ((tc >= 9 && tc <= 18) || (tc >= 20 && tc <= 22)) {
            uint32_t parity = raw[6] & 4;
            if (!parity)
                tr->frame_even = frame;
            else
                tr->frame_odd = frame;

            if (!tr->frame_even.empty() && !tr->frame_odd.empty()) {
                int64_t dt_s = static_cast<int64_t>(tr->frame_even.get_rx_timestamp()) -
                               static_cast<int64_t>(tr->frame_odd.get_rx_timestamp());
                if (dt_s < 0) dt_s = -dt_s;
                if (dt_s < 20) {
                    tr->pos = decode_frame_pos(tr->frame_even, tr->frame_odd);
                    // Auto-center scope on first aircraft fix if no GPS & > 200 NM from default
                    if (tr->pos.pos_valid && !has_gps_fix_ && !auto_centered_) {
                        float dlat = tr->pos.latitude - home_lat_;
                        float dlon = tr->pos.longitude - home_lon_;
                        if (dlat * dlat + dlon * dlon > 12.0f) {
                            home_lat_ = tr->pos.latitude;
                            home_lon_ = tr->pos.longitude;
                        }
                        auto_centered_ = true;
                    }
                }
            }
        } else if (tc == 19 && sub >= 1 && sub <= 4) {
            tr->vel = decode_frame_velo(frame);
        }
    } else if (df == 0 || df == 4 || df == 20) {
        uint8_t m_bit = raw[3] & (1 << 6);
        uint8_t q_bit = raw[3] & (1 << 4);
        if (!m_bit && q_bit) {
            int n = ((raw[2] & 31) << 6) | ((raw[3] & 0x80) >> 2) |
                    ((raw[3] & 0x20) >> 1) | (raw[3] & 15);
            tr->pos.altitude = 25 * n - 1000;
            tr->pos.alt_valid = true;
        }
    }

    if (df == 5 || df == 21 || (df == 17 && frame.get_msg_type() == 28 && frame.get_msg_sub() == 1)) {
        uint8_t* s = (df == 17) ? raw + 5 : raw + 2;
        uint16_t sq = ((s[1] & 0x80) >> 5) | ((s[0] & 0x02) >> 0) | ((s[0] & 0x08) >> 3);
        sq = static_cast<uint16_t>(sq * 10 + (((s[1] & 0x02) << 1) | ((s[1] & 0x08) >> 2) | ((s[1] & 0x20) >> 5)));
        sq = static_cast<uint16_t>(sq * 10 + (((s[0] & 0x01) << 2) | ((s[0] & 0x04) >> 1) | ((s[0] & 0x10) >> 4)));
        sq = static_cast<uint16_t>(sq * 10 + (((s[1] & 0x01) << 2) | ((s[1] & 0x04) >> 1) | ((s[1] & 0x10) >> 4)));
        tr->squawk = sq;
    }

    // If current selection is unused, auto-focus this aircraft
    if (!tracks_[selected_idx_].used) {
        selected_idx_ = static_cast<size_t>(tr - tracks_.data());
    }
}

void SkyRadarView::on_tick_second() {
    dot_rx.reset();
    dot_ok.reset();

    for (auto& tr : tracks_) {
        if (!tr.used) continue;
        tr.age++;
        if (tr.age > 180) {
            tr.used = false;
        }
    }

    if (geomap_view_) {
        if (++map_refresh_ticks_ >= 4) {
            map_refresh_ticks_ = 0;
            push_map_markers();
        }
    } else {
        update_telemetry_text();
    }
}

void SkyRadarView::on_frame_sync() {
    if (geomap_view_) return;
    // Smooth ~12 Hz radar sweep rotation
    if (++sweep_div_ >= 5) {
        sweep_div_ = 0;
        sweep_idx_ = (sweep_idx_ + 1) % 36;
        scope.set_state(&tracks_, selected_idx_, kRangeTable[range_idx_], sweep_idx_, home_lat_, home_lon_);
    }
}

void SkyRadarView::select_next(int32_t delta) {
    for (size_t step = 1; step <= MAX_TRACKS; ++step) {
        int32_t cand = (static_cast<int32_t>(selected_idx_) + delta * static_cast<int32_t>(step)) % static_cast<int32_t>(MAX_TRACKS);
        if (cand < 0) cand += static_cast<int32_t>(MAX_TRACKS);
        if (tracks_[cand].used) {
            selected_idx_ = static_cast<size_t>(cand);
            break;
        }
    }
    scope.set_state(&tracks_, selected_idx_, kRangeTable[range_idx_], sweep_idx_, home_lat_, home_lon_);
    update_telemetry_text();
}

void SkyRadarView::cycle_range() {
    range_idx_ = static_cast<uint8_t>((range_idx_ + 1) & 3u);
    btn_range.set_text(to_string_dec_uint(kRangeTable[range_idx_]) + "NM");
    scope.set_state(&tracks_, selected_idx_, kRangeTable[range_idx_], sweep_idx_, home_lat_, home_lon_);
    update_telemetry_text();
}

void SkyRadarView::clear_tracks() {
    for (auto& tr : tracks_) tr.used = false;
    selected_idx_ = 0;
    auto_centered_ = false;
    scope.set_state(&tracks_, selected_idx_, kRangeTable[range_idx_], sweep_idx_, home_lat_, home_lon_);
    update_telemetry_text();
}

void SkyRadarView::push_map_markers() {
    if (!geomap_view_) return;
    geomap_view_->clear_markers();

    const auto& sel = tracks_[selected_idx_];
    if (sel.used && sel.pos.pos_valid) {
        geomap_view_->update_tag(sel.label());
        geomap_view_->update_position(sel.pos.latitude, sel.pos.longitude,
                                      sel.vel.valid ? sel.vel.heading : 0,
                                      sel.pos.altitude, sel.ground_speed());
    }

    for (size_t i = 0; i < MAX_TRACKS; ++i) {
        if (i == selected_idx_) continue;
        const auto& tr = tracks_[i];
        if (!tr.used || !tr.pos.pos_valid) continue;
        GeoMarker m{};
        m.lat = tr.pos.latitude;
        m.lon = tr.pos.longitude;
        m.angle = tr.vel.valid ? tr.vel.heading : 0;
        m.tag = tr.label();
        m.color = alt_color(tr.pos.altitude);
        geomap_view_->store_marker(m);
    }
}

void SkyRadarView::open_world_map() {
    float lat = home_lat_;
    float lon = home_lon_;
    int32_t alt = 0;
    uint16_t hdg = 0;
    std::string tag = "HOME";

    const auto& sel = tracks_[selected_idx_];
    if (sel.used && sel.pos.pos_valid) {
        lat = sel.pos.latitude;
        lon = sel.pos.longitude;
        alt = sel.pos.altitude;
        hdg = sel.vel.valid ? sel.vel.heading : 0;
        tag = sel.label();
    } else {
        for (const auto& tr : tracks_) {
            if (tr.used && tr.pos.pos_valid) {
                lat = tr.pos.latitude;
                lon = tr.pos.longitude;
                alt = tr.pos.altitude;
                hdg = tr.vel.valid ? tr.vel.heading : 0;
                tag = tr.label();
                break;
            }
        }
    }

    geomap_view_ = nav_.push<GeoMapView>(
        tag,
        alt,
        GeoPos::alt_unit::FEET,
        GeoPos::spd_unit::KNOTS,
        lat,
        lon,
        hdg);
    nav_.set_on_pop([this]() {
        geomap_view_ = nullptr;
        scope.set_state(&tracks_, selected_idx_, kRangeTable[range_idx_], sweep_idx_, home_lat_, home_lon_);
        update_telemetry_text();
    });
    push_map_markers();
}

void SkyRadarView::update_telemetry_text() {
    size_t active = 0;
    size_t with_pos = 0;
    for (const auto& tr : tracks_) {
        if (tr.used) {
            active++;
            if (tr.pos.pos_valid) with_pos++;
        }
    }

    txt_summary.set("AC:" + to_string_dec_uint(active, 2, '0') +
                    " POS:" + to_string_dec_uint(with_pos, 2, '0') +
                    " FRM:" + to_string_dec_uint(total_frames_) +
                    " " + to_string_dec_uint(kRangeTable[range_idx_]) + "NM");

    const auto& sel = tracks_[selected_idx_];
    if (!sel.used) {
        txt_target.set("1090 MHz ATC: AWAITING AIRCRAFT");
        txt_kinematics.set("ALT: ---   SPD: ---   HDG: ---");
        return;
    }

    std::string line1 = "TGT:" + sel.label() + " [" + to_string_hex(sel.icao, 6) + "]";
    if (sel.squawk > 0) {
        line1 += " SQ:" + to_string_dec_uint(sel.squawk, 4, '0');
    } else {
        line1 += " H:" + to_string_dec_uint(sel.hits);
    }
    txt_target.set(line1);

    std::string line2 = "ALT:";
    line2 += sel.pos.alt_valid ? to_string_dec_int(sel.pos.altitude) + "ft" : "---";
    line2 += " SPD:";
    line2 += sel.vel.valid ? to_string_dec_int(sel.ground_speed()) + "kt" : "---";
    line2 += " HDG:";
    line2 += (sel.vel.valid && sel.vel.heading < 360) ? to_string_dec_uint(sel.vel.heading, 3, '0') : "---";
    txt_kinematics.set(line2);
}

}  // namespace ui::external_app::sky_radar
