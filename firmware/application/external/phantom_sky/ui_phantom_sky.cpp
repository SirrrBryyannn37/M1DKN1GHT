/*
 * ARMED-GHOST-v9 PhantomSky - Interactive 2D ADS-B Flight Simulator Implementation
 */
#include "ui_phantom_sky.hpp"

#include "baseband_api.hpp"
#include "manchester.hpp"
#include "portapack.hpp"
#include "portapack_shared_memory.hpp"
#include "radio.hpp"
#include "rtc_time.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

using namespace portapack;
using namespace adsb;

namespace ui::external_app::phantom_sky {

static const char* tx_block_text(radio::ghost::Block blk) {
    switch (blk) {
        case radio::ghost::Block::ProtectedBand:
            return "TX BLOCKED: PROTECTED BAND";
        case radio::ghost::Block::DutyTimeout:
            return "TX BLOCKED: 60s DUTY LIMIT";
        case radio::ghost::Block::NotArmed:
        default:
            return "TX BLOCKED: [SAFE] TAP HOME";
    }
}

static constexpr uint8_t kAdsbPreamble[16] = {1, 0, 1, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0};

static constexpr int16_t kSin10[36] = {
    0, 174, 342, 500, 643, 766, 866, 940, 985,
    1000, 985, 940, 866, 766, 643, 500, 342, 174,
    0, -174, -342, -500, -643, -766, -866, -940, -985,
    -1000, -985, -940, -866, -766, -643, -500, -342, -174};
static constexpr int16_t kCos10[36] = {
    1000, 985, 940, 866, 766, 643, 500, 342, 174,
    0, -174, -342, -500, -643, -766, -866, -940, -985,
    -1000, -985, -940, -866, -766, -643, -500, -342, -174,
    0, 174, 342, 500, 643, 766, 866, 940, 985};

static void draw_seg(ui::Painter& painter, int16_t x0, int16_t y0, int16_t x1, int16_t y1, ui::Color col) {
    int16_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int16_t dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx - dy;
    for (int i = 0; i < 180; ++i) {
        painter.fill_rectangle({x0, y0, 1, 1}, col);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = static_cast<int16_t>(err * 2);
        if (e2 > -dy) { err = static_cast<int16_t>(err - dy); x0 = static_cast<int16_t>(x0 + sx); }
        if (e2 < dx)  { err = static_cast<int16_t>(err + dx); y0 = static_cast<int16_t>(y0 + sy); }
    }
}

/* FlightScopeCanvas *****************************************************/

void FlightScopeCanvas::set_state(int16_t rel_x, int16_t rel_y, uint16_t heading,
                                  const std::array<TrailPt, TRAIL_LEN>* trail,
                                  bool tx_active, const char* callsign, int32_t alt_ft) {
    rel_x_ = rel_x;
    rel_y_ = rel_y;
    heading_ = heading % 360;
    trail_ = trail;
    tx_active_ = tx_active;
    callsign_ = callsign;
    alt_ft_ = alt_ft;
    set_dirty();
}

bool FlightScopeCanvas::on_touch(const ui::TouchEvent event) {
    if (event.type != ui::TouchEvent::Type::Start) return false;
    const auto r = screen_rect();
    if (!r.contains(event.point)) return false;

    int16_t cx = static_cast<int16_t>(r.left() + r.width() / 2);
    int16_t cy = static_cast<int16_t>(r.top() + r.height() / 2);
    int16_t ax = static_cast<int16_t>(cx + rel_x_);
    int16_t ay = static_cast<int16_t>(cy - rel_y_);
    if (on_tap_steer) {
        on_tap_steer(static_cast<int16_t>(event.point.x() - ax),
                     static_cast<int16_t>(ay - event.point.y()));
    }
    return true;
}

void FlightScopeCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg = tx_active_ ? ui::Color(16, 12, 4) : ui::Color(6, 12, 10);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, tx_active_ ? ui::Color::red() : ui::Color(28, 96, 204));

    const int16_t cx = static_cast<int16_t>(r.left() + r.width() / 2);
    const int16_t cy = static_cast<int16_t>(r.top() + r.height() / 2);

    // Tactical grid & range rings
    for (int16_t gx = 29; gx < r.width(); gx = static_cast<int16_t>(gx + 29)) {
        painter.draw_vline({static_cast<ui::Coord>(r.left() + gx), static_cast<ui::Coord>(r.top() + 1)}, r.height() - 2, ui::Color(18, 34, 28));
    }
    for (int16_t gy = 28; gy < r.height(); gy = static_cast<int16_t>(gy + 28)) {
        painter.draw_hline({static_cast<ui::Coord>(r.left() + 1), static_cast<ui::Coord>(r.top() + gy)}, r.width() - 2, ui::Color(18, 34, 28));
    }
    painter.draw_hline({static_cast<ui::Coord>(r.left() + 1), cy}, r.width() - 2, ui::Color(28, 60, 48));
    painter.draw_vline({cx, static_cast<ui::Coord>(r.top() + 1)}, r.height() - 2, ui::Color(28, 60, 48));

    // Breadcrumb flight path trail
    if (trail_) {
        for (const auto& pt : *trail_) {
            if (!pt.valid) continue;
            int16_t tx = static_cast<int16_t>(cx + pt.x);
            int16_t ty = static_cast<int16_t>(cy - pt.y);
            if (tx > r.left() + 2 && tx < r.right() - 2 && ty > r.top() + 2 && ty < r.bottom() - 2) {
                painter.fill_rectangle({static_cast<ui::Coord>(tx - 1), static_cast<ui::Coord>(ty - 1), 2, 2}, ui::Color(28, 96, 204));
            }
        }
    }

    // Live aircraft blip & heading vector
    int16_t px = static_cast<int16_t>(cx + rel_x_);
    int16_t py = static_cast<int16_t>(cy - rel_y_);
    size_t h_idx = ((heading_ + 5) / 10) % 36;
    int16_t vx = static_cast<int16_t>(px + (18 * kSin10[h_idx]) / 1000);
    int16_t vy = static_cast<int16_t>(py - (18 * kCos10[h_idx]) / 1000);
    ui::Color acol = tx_active_ ? ui::Color::red() : ui::Color(92, 212, 255);
    draw_seg(painter, px, py, vx, vy, acol);
    painter.fill_rectangle({static_cast<ui::Coord>(px - 3), static_cast<ui::Coord>(py - 3), 7, 7}, acol);
    painter.draw_rectangle({static_cast<ui::Coord>(px - 6), static_cast<ui::Coord>(py - 6), 13, 13}, ui::Color::white());

    // Aircraft data tag
    std::string tag = std::string(callsign_) + " FL" + to_string_dec_int(alt_ft_ / 100);
    int16_t lx = static_cast<int16_t>(px + 8);
    int16_t ly = static_cast<int16_t>(py - 6);
    if (lx + static_cast<int16_t>(tag.size() * 5) > r.right() - 2) lx = static_cast<int16_t>(px - static_cast<int16_t>(tag.size() * 5) - 6);
    if (ly < r.top() + 2) ly = static_cast<int16_t>(r.top() + 2);
    painter.draw_string({lx, ly}, ui::font::fixed_5x8, ui::Color::white(), bg, tag);

    painter.draw_string({static_cast<ui::Coord>(r.left() + 4), static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, tx_active_ ? ui::Color::red() : ui::Color::cyan(), bg,
                        tx_active_ ? "1090MHz TX" : "SIM READY");
}

/* PhantomSkyView ********************************************************/

PhantomSkyView::PhantomSkyView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_adsb_tx);

    add_children({
        &field_preset,
        &field_pattern,
        &lbl_g,
        &field_gain,
        &txt_tx,
        &lbl_alt,
        &field_alt,
        &lbl_spd,
        &field_spd,
        &lbl_hdg,
        &field_hdg,
        &scope,
        &txt_pos,
        &txt_stat,
        &btn_reset,
        &btn_tx,
    });

    lbl_g.set_style(ui::Theme::getInstance()->fg_light);
    lbl_alt.set_style(ui::Theme::getInstance()->fg_light);
    lbl_spd.set_style(ui::Theme::getInstance()->fg_light);
    lbl_hdg.set_style(ui::Theme::getInstance()->fg_light);
    txt_tx.set_style(ui::Theme::getInstance()->fg_green);
    txt_pos.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_stat.set_style(ui::Theme::getInstance()->fg_yellow);

    field_gain.set_value(std::min<int32_t>(20, radio::tx_gain_clamp_db()), false);
    field_alt.set_value(alt_ft_);
    field_spd.set_value(speed_kt_);
    field_hdg.set_value(heading_);

    field_gain.on_change = [this](int32_t v) {
        const int32_t max_g = static_cast<int32_t>(radio::tx_gain_clamp_db());
        if (v > max_g) {
            field_gain.set_value(max_g, false);
            v = max_g;
        }
        transmitter_model.set_tx_gain(static_cast<uint8_t>(v));
    };

    field_preset.on_change = [this](size_t idx, ui::OptionsField::value_t) { apply_preset(idx); };
    field_pattern.on_change = [this](size_t idx, ui::OptionsField::value_t) { pattern_ = static_cast<uint8_t>(idx); };
    field_alt.on_change = [this](int32_t v) { alt_ft_ = v; encode_current_frames(); };
    field_spd.on_change = [this](int32_t v) { speed_kt_ = static_cast<uint16_t>(v); encode_current_frames(); };
    field_hdg.on_change = [this](int32_t v) { heading_ = static_cast<uint16_t>(v); encode_current_frames(); };

    scope.on_tap_steer = [this](int16_t dx, int16_t dy) {
        if (dx == 0 && dy == 0) return;
        float ang = std::atan2(static_cast<float>(dx), static_cast<float>(dy)) * 57.29578f;
        if (ang < 0.0f) ang += 360.0f;
        heading_ = static_cast<uint16_t>((static_cast<int32_t>(ang) / 5) * 5) % 360;
        field_hdg.set_value(heading_);
        pattern_ = 1;  // Switch to Straight on manual steer
        field_pattern.set_selected_index(1, false);
        encode_current_frames();
        scope.set_state(rel_x_, rel_y_, heading_, &trail_, tx_active_, callsign_, alt_ft_);
    };

    btn_reset.on_select = [this](ui::Button&) {
        cur_lat_ = base_lat_;
        cur_lon_ = base_lon_;
        rel_x_ = 0;
        rel_y_ = 0;
        for (auto& p : trail_) p.valid = false;
        encode_current_frames();
        update_telemetry();
    };

    btn_tx.on_select = [this](ui::Button&) {
        if (tx_active_)
            stop_tx();
        else
            start_tx();
    };

    sig_tick_ = rtc_time::signal_tick_second += [this]() { on_tick_second(); };
    apply_preset(0);
}

PhantomSkyView::~PhantomSkyView() {
    rtc_time::signal_tick_second -= sig_tick_;
    stop_tx();
    baseband::shutdown();
}

void PhantomSkyView::focus() {
    btn_tx.focus();
}

bool PhantomSkyView::on_encoder(const ui::EncoderEvent delta) {
    int32_t h = static_cast<int32_t>(heading_) + (delta > 0 ? 10 : -10);
    if (h < 0) h += 360;
    if (h >= 360) h -= 360;
    heading_ = static_cast<uint16_t>(h);
    field_hdg.set_value(heading_);
    encode_current_frames();
    scope.set_state(rel_x_, rel_y_, heading_, &trail_, tx_active_, callsign_, alt_ft_);
    return true;
}

void PhantomSkyView::apply_preset(size_t idx) {
    if (idx == 0) {
        icao_ = 0xA1B2C3u; std::memcpy(callsign_, "M1DK01  ", 8); squawk_ = 1200; alt_ft_ = 24000; speed_kt_ = 420;
    } else if (idx == 1) {
        icao_ = 0xA77001u; std::memcpy(callsign_, "TEST7700", 8); squawk_ = 7700; alt_ft_ = 12000; speed_kt_ = 260;
    } else if (idx == 2) {
        icao_ = 0xAE0099u; std::memcpy(callsign_, "NAVY99  ", 8); squawk_ = 4401; alt_ft_ = 32000; speed_kt_ = 520;
    } else {
        icao_ = 0xA5A801u; std::memcpy(callsign_, "SAR01   ", 8); squawk_ = 1200; alt_ft_ = 2500; speed_kt_ = 130;
    }
    callsign_[8] = '\0';
    field_alt.set_value(alt_ft_);
    field_spd.set_value(speed_kt_);
    encode_current_frames();
    update_telemetry();
}

void PhantomSkyView::step_flight() {
    if (pattern_ == 3) return;  // Static

    if (pattern_ == 0) {
        heading_ = static_cast<uint16_t>((heading_ + 10) % 360);
        field_hdg.set_value(heading_);
    } else if (pattern_ == 2) {
        fig8_tick_++;
        int32_t turn = ((fig8_tick_ / 18) & 1u) ? -15 : 15;
        int32_t nh = (static_cast<int32_t>(heading_) + turn) % 360;
        if (nh < 0) nh += 360;
        heading_ = static_cast<uint16_t>(nh);
        field_hdg.set_value(heading_);
    }

    size_t h_idx = ((heading_ + 5) / 10) % 36;
    // Scale step cleanly for visual motion (~20x accelerated demo kinematics in lab)
    float nm_step = (static_cast<float>(speed_kt_) / 3600.0f) * 8.0f;
    cur_lat_ += (nm_step * (static_cast<float>(kCos10[h_idx]) / 1000.0f)) / 60.0f;
    cur_lon_ += (nm_step * (static_cast<float>(kSin10[h_idx]) / 1000.0f)) / 46.0f;

    rel_x_ = static_cast<int16_t>((cur_lon_ - base_lon_) * 46.0f * 4.0f);
    rel_y_ = static_cast<int16_t>((cur_lat_ - base_lat_) * 60.0f * 4.0f);
    if (rel_x_ > 96 || rel_x_ < -96 || rel_y_ > 68 || rel_y_ < -68) {
        // Wrap smoothly back inside radar view
        cur_lat_ = base_lat_;
        cur_lon_ = base_lon_;
        rel_x_ = 0;
        rel_y_ = 0;
    }

    trail_[trail_head_] = {rel_x_, rel_y_, true};
    trail_head_ = (trail_head_ + 1) % TRAIL_LEN;
    encode_current_frames();
}

void PhantomSkyView::encode_current_frames() {
    encode_frame_pos(frames_[0], icao_, alt_ft_, cur_lat_, cur_lon_, 0);
    encode_frame_pos(frames_[1], icao_, alt_ft_, cur_lat_, cur_lon_, 1);
    encode_frame_id(frames_[2], icao_, std::string(callsign_));
    encode_frame_velo(frames_[3], icao_, speed_kt_, static_cast<float>(heading_), 0);
    encode_frame_squawk(frames_[4], squawk_);
}

void PhantomSkyView::transmit_next_frame() {
    uint8_t* bin_ptr = shared_memory.bb_data.data;
    std::memset(bin_ptr, 0, 256);
    std::memcpy(bin_ptr, kAdsbPreamble, 16);
    manchester_encode(bin_ptr + 16, frames_[frame_idx_].get_raw_data(), 112, 0);
    baseband::set_adsb();
    frame_idx_ = static_cast<uint8_t>((frame_idx_ + 1) % 5);
    tx_count_++;
}

void PhantomSkyView::start_tx() {
    const auto blk = radio::tx_block_reason(1'090'000'000LL);
    if (blk != radio::ghost::Block::None) {
        txt_tx.set("BLK!");
        txt_tx.set_style(ui::Theme::getInstance()->fg_red);
        txt_stat.set(tx_block_text(blk));
        txt_stat.set_style(ui::Theme::getInstance()->fg_red);
        block_msg_hold_s_ = 4;
        return;
    }

    encode_current_frames();
    const uint8_t tx_g = std::min<uint8_t>(static_cast<uint8_t>(field_gain.value()), radio::tx_gain_clamp_db());
    if (field_gain.value() != tx_g) {
        field_gain.set_value(tx_g, false);
    }
    transmitter_model.set_target_frequency(1'090'000'000ULL);
    transmitter_model.set_sampling_rate(4'000'000);
    transmitter_model.set_baseband_bandwidth(6'000'000);
    transmitter_model.set_tx_gain(tx_g);
    transmitter_model.set_rf_amp(false);
    transmitter_model.enable();

    if (!radio::tx_active()) {
        transmitter_model.disable();
        const auto post_blk = radio::tx_block_reason(1'090'000'000LL);
        txt_tx.set("BLK!");
        txt_tx.set_style(ui::Theme::getInstance()->fg_red);
        txt_stat.set(post_blk != radio::ghost::Block::None ? tx_block_text(post_blk) : "TX BLOCKED: [SAFE]");
        txt_stat.set_style(ui::Theme::getInstance()->fg_red);
        block_msg_hold_s_ = 4;
        return;
    }

    block_msg_hold_s_ = 0;
    tx_active_ = true;
    tx_count_ = 0;
    btn_tx.set_text("STOP ADS-B LAB");
    txt_tx.set("TX!!");
    txt_tx.set_style(ui::Theme::getInstance()->fg_red);
    txt_stat.set_style(ui::Theme::getInstance()->fg_red);
    update_telemetry();
}

void PhantomSkyView::stop_tx() {
    tx_active_ = false;
    transmitter_model.disable();
    btn_tx.set_text("TX ADS-B LAB");
    txt_tx.set("STBY");
    txt_tx.set_style(ui::Theme::getInstance()->fg_green);
    update_telemetry();
}

void PhantomSkyView::on_frame_sync() {
    if (!tx_active_) return;
    if (!radio::tx_active()) {
        const auto blk = radio::tx_block_reason(1'090'000'000LL);
        stop_tx();
        txt_tx.set("BLK!");
        txt_tx.set_style(ui::Theme::getInstance()->fg_red);
        txt_stat.set(blk != radio::ghost::Block::None ? tx_block_text(blk) : "TX BLOCKED: [SAFE]");
        txt_stat.set_style(ui::Theme::getInstance()->fg_red);
        block_msg_hold_s_ = 4;
        return;
    }
    // Transmit 1 ADS-B burst every ~4 display frames (~15 Hz, matching 50-65 ms spacing)
    if (++tx_div_ >= 4) {
        tx_div_ = 0;
        transmit_next_frame();
    }
}

void PhantomSkyView::on_tick_second() {
    if (!tx_active_ && block_msg_hold_s_ > 0) {
        block_msg_hold_s_--;
        if (block_msg_hold_s_ == 0) {
            txt_tx.set("STBY");
            txt_tx.set_style(ui::Theme::getInstance()->fg_green);
            txt_stat.set_style(ui::Theme::getInstance()->fg_yellow);
        }
    }
    step_flight();
    update_telemetry();
}

void PhantomSkyView::update_telemetry() {
    txt_pos.set("LAT:" + to_string_decimal(cur_lat_, 2) +
                " LON:" + to_string_decimal(cur_lon_, 2) +
                " SQ:" + to_string_dec_uint(squawk_, 4, '0'));
    if (tx_active_) {
        txt_stat.set("TX 1090MHz | FRMS:" + to_string_dec_uint(tx_count_) + " | " + std::string(callsign_));
    } else if (block_msg_hold_s_ == 0) {
        txt_stat.set_style(ui::Theme::getInstance()->fg_yellow);
        txt_stat.set("FARADAY LAB - TAP TO STEER");
    }
    scope.set_state(rel_x_, rel_y_, heading_, &trail_, tx_active_, callsign_, alt_ft_);
}

}  // namespace ui::external_app::phantom_sky
