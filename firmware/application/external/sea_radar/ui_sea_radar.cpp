/*
 * ARMED-GHOST-v9 SeaRadar - Live 2D Maritime AIS Ship Radar Implementation
 */
#include "ui_sea_radar.hpp"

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

namespace ui::external_app::sea_radar {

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

static constexpr uint16_t kRanges[4] = {5, 15, 30, 60};

static float ais_norm_deg(int32_t normalized) {
    return (static_cast<float>(normalized) * 5.0f) / 3000000.0f;
}

__attribute__((optimize("no-tree-switch-conversion")))
static const char* nav_short(uint8_t st) {
    if (st == 0) return "UNDERWAY";
    if (st == 1) return "ANCHORED";
    if (st == 5) return "MOORED";
    if (st == 7) return "FISHING";
    if (st == 8) return "SAILING";
    if (st == 11 || st == 12) return "TOWING";
    if (st == 14) return "SAR/MOB!";
    return "VESSEL";
}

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
        draw_seg(painter,
                 static_cast<int16_t>(cx + (r * kSin10[i]) / 1000),
                 static_cast<int16_t>(cy - (r * kCos10[i]) / 1000),
                 static_cast<int16_t>(cx + (r * kSin10[j]) / 1000),
                 static_cast<int16_t>(cy - (r * kCos10[j]) / 1000),
                 col);
    }
}

std::string VesselTrack::label() const {
    if (name[0] != '\0') return std::string(name);
    return to_string_dec_uint(mmsi, 9, '0');
}

/* NauticalRadarCanvas ***************************************************/

void NauticalRadarCanvas::set_state(const std::array<VesselTrack, MAX_VESSELS>* vessels,
                                    size_t selected,
                                    uint16_t range_nm,
                                    uint16_t sweep_idx,
                                    float home_lat,
                                    float home_lon,
                                    const char* ch_tag) {
    vessels_ = vessels;
    selected_ = selected;
    range_nm_ = range_nm;
    sweep_idx_ = sweep_idx % 36;
    home_lat_ = home_lat;
    home_lon_ = home_lon;
    ch_tag_ = ch_tag;
    set_dirty();
}

void NauticalRadarCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(3, 12, 24);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, ui::Color(232, 128, 0));

    const int16_t cx = static_cast<int16_t>(r.left() + r.width() / 2);
    const int16_t cy = static_cast<int16_t>(r.top() + r.height() / 2);
    const int16_t max_r = 86;

    draw_circle(painter, cx, cy, 29, ui::Color(24, 62, 136));
    draw_circle(painter, cx, cy, 58, ui::Color(24, 62, 136));
    draw_circle(painter, cx, cy, max_r, ui::Color(28, 136, 255));
    painter.draw_hline({static_cast<ui::Coord>(cx - max_r), cy}, max_r * 2 + 1, ui::Color(14, 34, 74));
    painter.draw_vline({cx, static_cast<ui::Coord>(cy - max_r)}, max_r * 2 + 1, ui::Color(14, 34, 74));

    painter.draw_string({static_cast<ui::Coord>(r.left() + 3), static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, ui::Color::cyan(), bg, to_string_dec_uint(range_nm_) + "NM");
    painter.draw_string({static_cast<ui::Coord>(r.right() - 28), static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, ui::Color(92, 212, 255), bg, ch_tag_);
    painter.draw_string({static_cast<ui::Coord>(cx - 2), static_cast<ui::Coord>(r.top() + 2)},
                        ui::font::fixed_5x8, ui::Color::cyan(), bg, "N");

    // Rotating maritime cyan sweep beam
    size_t tr = (sweep_idx_ + 35) % 36;
    draw_seg(painter, cx, cy,
             static_cast<int16_t>(cx + (max_r * kSin10[tr]) / 1000),
             static_cast<int16_t>(cy - (max_r * kCos10[tr]) / 1000),
             ui::Color(28, 96, 204));
    draw_seg(painter, cx, cy,
             static_cast<int16_t>(cx + (max_r * kSin10[sweep_idx_]) / 1000),
             static_cast<int16_t>(cy - (max_r * kCos10[sweep_idx_]) / 1000),
             ui::Color::cyan());

    painter.fill_rectangle({static_cast<ui::Coord>(cx - 2), static_cast<ui::Coord>(cy - 2), 5, 5}, ui::Color::white());

    if (!vessels_) return;

    const float cos_lat = std::cos(home_lat_ * 0.01745329f);
    const float px_per_nm = static_cast<float>(max_r) / static_cast<float>(range_nm_);

    for (size_t i = 0; i < MAX_VESSELS; ++i) {
        const auto& v = (*vessels_)[i];
        if (!v.used || !v.has_pos) continue;

        float dn = (v.lat - home_lat_) * 60.0f;
        float de = (v.lon - home_lon_) * 60.0f * cos_lat;
        int16_t px = static_cast<int16_t>(cx + static_cast<int32_t>(de * px_per_nm));
        int16_t py = static_cast<int16_t>(cy - static_cast<int32_t>(dn * px_per_nm));

        int32_t dx = px - cx, dy = py - cy;
        if (dx * dx + dy * dy > static_cast<int32_t>(max_r) * max_r) {
            float d = std::sqrt(static_cast<float>(dx * dx + dy * dy));
            if (d > 1.0f) {
                px = static_cast<int16_t>(cx + (dx * (max_r - 2)) / static_cast<int32_t>(d));
                py = static_cast<int16_t>(cy + (dy * (max_r - 2)) / static_cast<int32_t>(d));
            }
        }

        ui::Color col = (v.nav_status == 14) ? ui::Color::red()
                        : (v.nav_status == 0 ? ui::Color::green() : ui::Color(92, 212, 255));

        if (v.heading < 360) {
            size_t h_idx = ((v.heading + 5) / 10) % 36;
            draw_seg(painter, px, py,
                     static_cast<int16_t>(px + (12 * kSin10[h_idx]) / 1000),
                     static_cast<int16_t>(py - (12 * kCos10[h_idx]) / 1000),
                     col);
        }

        painter.fill_rectangle({static_cast<ui::Coord>(px - 2), static_cast<ui::Coord>(py - 2), 5, 5}, col);
        if (i == selected_) {
            painter.draw_rectangle({static_cast<ui::Coord>(px - 5), static_cast<ui::Coord>(py - 5), 11, 11}, ui::Color::white());
        }

        std::string tag = v.label();
        if (tag.size() > 7) tag.resize(7);
        int16_t tx = static_cast<int16_t>(px + 5);
        int16_t ty = static_cast<int16_t>(py - 4);
        if (tx + static_cast<int16_t>(tag.size() * 5) > r.right() - 2)
            tx = static_cast<int16_t>(px - static_cast<int16_t>(tag.size() * 5) - 5);
        if (ty < r.top() + 2) ty = static_cast<int16_t>(r.top() + 2);
        if (ty > r.bottom() - 10) ty = static_cast<int16_t>(r.bottom() - 10);
        painter.draw_string({tx, ty}, ui::font::fixed_5x8, (i == selected_) ? ui::Color::white() : col, bg, tag);
    }
}

/* SeaRadarView **********************************************************/

SeaRadarView::SeaRadarView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_ais);

    add_children({
        &lbl_top,
        &field_lna,
        &field_vga,
        &field_amp,
        &rssi,
        &field_vol,
        &scope,
        &txt_ship,
        &txt_nav,
        &txt_stat,
        &btn_rng,
        &btn_ch,
        &btn_next,
        &btn_map,
    });

    txt_ship.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_nav.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_stat.set_style(ui::Theme::getInstance()->fg_green);

    btn_rng.on_select = [this](ui::Button&) { cycle_range(); };
    btn_ch.on_select = [this](ui::Button&) { cycle_channel(); };
    btn_next.on_select = [this](ui::Button&) { select_next(1); };
    btn_map.on_select = [this](ui::Button&) { open_map(); };

    sig_tick_ = rtc_time::signal_tick_second += [this]() { on_tick_second(); };

    if (portapack::persistent_memory::beep_on_packets()) {
        audio::set_rate(audio::Rate::Hz_24000);
        audio::output::start();
    }

    if (!settings_.loaded()) {
        field_lna.set_value(32);
        field_vga.set_value(32);
    }

    receiver_model.set_sampling_rate(2457600);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_target_frequency(162025000LL);
    receiver_model.enable();

    scope.set_state(&vessels_, selected_, kRanges[range_idx_], sweep_idx_, home_lat_, home_lon_, "88B");
    update_text();
}

SeaRadarView::~SeaRadarView() {
    rtc_time::signal_tick_second -= sig_tick_;
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void SeaRadarView::focus() {
    btn_next.focus();
}

bool SeaRadarView::on_encoder(const ui::EncoderEvent delta) {
    select_next(delta > 0 ? 1 : -1);
    return true;
}

VesselTrack* SeaRadarView::find_or_alloc(uint32_t mmsi) {
    VesselTrack* free_slot = nullptr;
    VesselTrack* oldest = &vessels_[0];
    for (auto& v : vessels_) {
        if (v.used && v.mmsi == mmsi) return &v;
        if (!v.used && !free_slot) free_slot = &v;
        if (v.used && v.age > oldest->age) oldest = &v;
    }
    VesselTrack* t = free_slot ? free_slot : oldest;
    *t = VesselTrack{};
    t->used = true;
    t->mmsi = mmsi;
    return t;
}

void SeaRadarView::on_gps(const GPSPosDataMessage* msg) {
    home_lat_ = msg->lat;
    home_lon_ = msg->lon;
    has_gps_ = true;
}

void SeaRadarView::on_packet(const ais::Packet& packet) {
    total_rx_++;
    VesselTrack* v = find_or_alloc(packet.source_id());
    v->hits++;
    v->age = 0;

    auto set_pos = [&](ais::Latitude la, ais::Longitude lo) {
        if (la.is_valid() && lo.is_valid()) {
            v->lat = ais_norm_deg(la.normalized());
            v->lon = ais_norm_deg(lo.normalized());
            v->has_pos = true;
            if (!has_gps_ && !auto_centered_) {
                float dlat = v->lat - home_lat_;
                float dlon = v->lon - home_lon_;
                if (dlat * dlat + dlon * dlon > 2.0f) {
                    home_lat_ = v->lat;
                    home_lon_ = v->lon;
                }
                auto_centered_ = true;
            }
        }
    };

    auto set_name = [&](const std::string& raw) {
        std::string s = raw;
        while (!s.empty() && (s.back() == '@' || s.back() == ' ')) s.pop_back();
        if (!s.empty()) {
            std::strncpy(v->name, s.c_str(), 13);
            v->name[13] = '\0';
        }
    };

    switch (packet.message_id()) {
        case 1:
        case 2:
        case 3:
            v->nav_status = static_cast<uint8_t>(packet.read(38, 4));
            v->sog_x10 = static_cast<uint16_t>(packet.read(50, 10));
            set_pos(packet.latitude(89), packet.longitude(61));
            v->heading = static_cast<uint16_t>(packet.read(128, 9));
            if (v->heading >= 360) v->heading = static_cast<uint16_t>(packet.read(116, 12) / 10);
            break;
        case 4:
            set_pos(packet.latitude(107), packet.longitude(79));
            break;
        case 5:
            set_name(packet.text(112, 20));
            break;
        case 18:
            v->sog_x10 = static_cast<uint16_t>(packet.read(46, 10));
            set_pos(packet.latitude(85), packet.longitude(57));
            v->heading = static_cast<uint16_t>(packet.read(124, 9));
            if (v->heading >= 360) v->heading = static_cast<uint16_t>(packet.read(112, 12) / 10);
            break;
        case 21:
            set_name(packet.text(43, 20));
            set_pos(packet.latitude(192), packet.longitude(164));
            break;
        case 24:
            if (packet.read(38, 2) == 0) set_name(packet.text(40, 20));
            break;
        default:
            break;
    }

    if (!vessels_[selected_].used) {
        selected_ = static_cast<size_t>(v - vessels_.data());
    }
    if (portapack::persistent_memory::beep_on_packets()) {
        baseband::request_audio_beep(900, 24000, 50);
    }
}

void SeaRadarView::on_tick_second() {
    for (auto& v : vessels_) {
        if (!v.used) continue;
        v.age++;
        if (v.age > 600) v.used = false;
    }
    if (ch_mode_ == 0) {
        if (++hop_sec_ >= 5) {
            hop_sec_ = 0;
            on_87b_ = !on_87b_;
            receiver_model.set_target_frequency(on_87b_ ? 161975000LL : 162025000LL);
        }
    }
    if (!geomap_) update_text();
}

void SeaRadarView::on_frame_sync() {
    if (geomap_) return;
    if (++sweep_div_ >= 5) {
        sweep_div_ = 0;
        sweep_idx_ = (sweep_idx_ + 1) % 36;
        scope.set_state(&vessels_, selected_, kRanges[range_idx_], sweep_idx_, home_lat_, home_lon_, on_87b_ ? "87B" : "88B");
    }
}

void SeaRadarView::cycle_range() {
    range_idx_ = static_cast<uint8_t>((range_idx_ + 1) & 3u);
    btn_rng.set_text(to_string_dec_uint(kRanges[range_idx_]) + "NM");
    update_text();
}

void SeaRadarView::cycle_channel() {
    ch_mode_ = static_cast<uint8_t>((ch_mode_ + 1) % 3);
    if (ch_mode_ == 0) {
        btn_ch.set_text("AUTO");
    } else if (ch_mode_ == 1) {
        on_87b_ = true;
        receiver_model.set_target_frequency(161975000LL);
        btn_ch.set_text("87B");
    } else {
        on_87b_ = false;
        receiver_model.set_target_frequency(162025000LL);
        btn_ch.set_text("88B");
    }
}

void SeaRadarView::select_next(int32_t delta) {
    for (size_t step = 1; step <= MAX_VESSELS; ++step) {
        int32_t c = (static_cast<int32_t>(selected_) + delta * static_cast<int32_t>(step)) % static_cast<int32_t>(MAX_VESSELS);
        if (c < 0) c += static_cast<int32_t>(MAX_VESSELS);
        if (vessels_[c].used) { selected_ = static_cast<size_t>(c); break; }
    }
    update_text();
}

void SeaRadarView::open_map() {
    float lat = home_lat_, lon = home_lon_;
    uint16_t hdg = 0;
    std::string tag = "SHORE";
    const auto& sel = vessels_[selected_];
    if (sel.used && sel.has_pos) {
        lat = sel.lat; lon = sel.lon; hdg = (sel.heading < 360) ? sel.heading : 0; tag = sel.label();
    }
    geomap_ = nav_.push<GeoMapView>(tag, 0, GeoPos::alt_unit::METERS, GeoPos::spd_unit::KNOTS, lat, lon, hdg);
    nav_.set_on_pop([this]() { geomap_ = nullptr; update_text(); });
    for (size_t i = 0; i < MAX_VESSELS; ++i) {
        if (i == selected_ || !vessels_[i].used || !vessels_[i].has_pos) continue;
        GeoMarker m{};
        m.lat = vessels_[i].lat;
        m.lon = vessels_[i].lon;
        m.angle = (vessels_[i].heading < 360) ? vessels_[i].heading : 0;
        m.tag = vessels_[i].label();
        m.color = ui::Color::cyan();
        geomap_->store_marker(m);
    }
}

void SeaRadarView::update_text() {
    size_t ships = 0, pos_cnt = 0;
    for (const auto& v : vessels_) {
        if (v.used) { ships++; if (v.has_pos) pos_cnt++; }
    }
    txt_stat.set("SHIPS:" + to_string_dec_uint(ships, 2, '0') +
                 " POS:" + to_string_dec_uint(pos_cnt, 2, '0') +
                 " RX:" + to_string_dec_uint(total_rx_) +
                 " " + to_string_dec_uint(kRanges[range_idx_]) + "NM");

    const auto& sel = vessels_[selected_];
    if (!sel.used) {
        txt_ship.set("AIS MARINE: SCANNING 87B/88B");
        txt_nav.set("SOG:--.-kt HDG:--- STAT:--");
        return;
    }

    txt_ship.set("SHIP:" + sel.label() + " H:" + to_string_dec_uint(sel.hits));
    std::string sog = (sel.sog_x10 < 1022)
                          ? (to_string_dec_uint(sel.sog_x10 / 10) + "." + to_string_dec_uint(sel.sog_x10 % 10))
                          : "--";
    std::string hdg = (sel.heading < 360) ? to_string_dec_uint(sel.heading, 3, '0') : "---";
    txt_nav.set("SOG:" + sog + "kt HDG:" + hdg + " " + nav_short(sel.nav_status));
}

}  // namespace ui::external_app::sea_radar
