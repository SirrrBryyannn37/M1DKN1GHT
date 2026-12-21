/*
 * ARMED-GHOST-v9 TireWatch - Live 2D Vehicle & TPMS Arrival Radar Implementation
 */
#include "ui_tire_watch.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "file_path.hpp"
#include "portapack.hpp"
#include "portapack_persistent_memory.hpp"
#include "rtc_time.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

using namespace portapack;

namespace ui::external_app::tire_watch {

__attribute__((optimize("no-tree-switch-conversion")))
static const char* tpms_brand(tpms::Reading::Type t) {
    if (t == tpms::Reading::Type::Schrader) return "Schradr";
    if (t == tpms::Reading::Type::GMC_96) return "GM/Chev";
    if (t == tpms::Reading::Type::Toyota) return "Toyota";
    if (t == tpms::Reading::Type::Ford) return "Ford";
    if (t == tpms::Reading::Type::Nissan) return "Nissan";
    if (t == tpms::Reading::Type::Kia) return "Kia";
    if (t == tpms::Reading::Type::Hyundai_VDO) return "Hyundai";
    if (t == tpms::Reading::Type::Renault) return "Renault";
    if (t == tpms::Reading::Type::FLM_64 || t == tpms::Reading::Type::FLM_72 || t == tpms::Reading::Type::FLM_80) {
        return "FLM/OEM";
    }
    return "TPMS";
}

/* CarChassisCanvas ******************************************************/

void CarChassisCanvas::set_data(const std::array<TireSensor, MAX_SENSORS>* sensors, size_t selected, const char* band_tag) {
    sensors_ = sensors;
    selected_ = selected;
    band_tag_ = band_tag;
    set_dirty();
}

void CarChassisCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(6, 10, 14);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, ui::Color(232, 128, 0));

    // Top HUD badges
    painter.draw_string({static_cast<ui::Coord>(r.left() + 4), static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, ui::Color(28, 136, 255), bg, "VEHICLE TPMS");
    painter.draw_string({static_cast<ui::Coord>(r.right() - 48), static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, ui::Color::cyan(), bg, band_tag_);

    // Draw top-down 2D tactical car silhouette centered in canvas
    const int16_t cx = static_cast<int16_t>(r.left() + r.width() / 2);
    const int16_t cy = static_cast<int16_t>(r.top() + r.height() / 2 + 4);

    // Car outer body (56 x 124)
    painter.fill_rectangle({static_cast<ui::Coord>(cx - 26), static_cast<ui::Coord>(cy - 58), 52, 116}, ui::Color(16, 30, 44));
    painter.draw_rectangle({static_cast<ui::Coord>(cx - 26), static_cast<ui::Coord>(cy - 58), 52, 116}, ui::Color(60, 170, 210));
    // Nose / hood & trunk taper lines
    painter.fill_rectangle({static_cast<ui::Coord>(cx - 20), static_cast<ui::Coord>(cy - 63), 40, 6}, ui::Color(30, 80, 110));
    painter.fill_rectangle({static_cast<ui::Coord>(cx - 20), static_cast<ui::Coord>(cy + 57), 40, 5}, ui::Color(30, 60, 85));
    // Windshield & rear glass
    painter.fill_rectangle({static_cast<ui::Coord>(cx - 20), static_cast<ui::Coord>(cy - 34), 40, 16}, ui::Color(25, 110, 150));
    painter.fill_rectangle({static_cast<ui::Coord>(cx - 18), static_cast<ui::Coord>(cy + 20), 36, 12}, ui::Color(20, 85, 120));
    // Cabin roof
    painter.draw_rectangle({static_cast<ui::Coord>(cx - 17), static_cast<ui::Coord>(cy - 16), 34, 34}, ui::Color(40, 120, 155));

    // Wheel coordinates & 4 corner telemetry cards (FL, FR, RL, RR)
    struct WheelSlot {
        int16_t wx, wy;
        int16_t cx, cy;
        const char* label;
    };
    const WheelSlot slots[4] = {
        {static_cast<int16_t>(cx - 34), static_cast<int16_t>(cy - 44), static_cast<int16_t>(r.left() + 4),   static_cast<int16_t>(r.top() + 20), "FL"},
        {static_cast<int16_t>(cx + 26), static_cast<int16_t>(cy - 44), static_cast<int16_t>(r.right() - 78), static_cast<int16_t>(r.top() + 20), "FR"},
        {static_cast<int16_t>(cx - 34), static_cast<int16_t>(cy + 20), static_cast<int16_t>(r.left() + 4),   static_cast<int16_t>(r.top() + 104), "RL"},
        {static_cast<int16_t>(cx + 26), static_cast<int16_t>(cy + 20), static_cast<int16_t>(r.right() - 78), static_cast<int16_t>(r.top() + 104), "RR"},
    };

    // Map up to 4 most-recently-seen sensors to the 4 wheel gauges
    size_t mapped[4] = {MAX_SENSORS, MAX_SENSORS, MAX_SENSORS, MAX_SENSORS};
    if (sensors_) {
        size_t m = 0;
        for (size_t i = 0; i < MAX_SENSORS && m < 4; ++i) {
            if ((*sensors_)[i].used) mapped[m++] = i;
        }
    }

    for (int k = 0; k < 4; ++k) {
        const auto& s = slots[k];
        bool has = (sensors_ != nullptr && mapped[k] < MAX_SENSORS);
        ui::Color wcol = ui::Color(45, 55, 65);
        ui::Color border = ui::Color(35, 65, 85);

        if (has) {
            const auto& sens = (*sensors_)[mapped[k]];
            if (sens.psi >= 0 && sens.psi < 24)
                wcol = ui::Color::red();
            else if (sens.psi >= 24 && sens.psi <= 45)
                wcol = ui::Color::green();
            else if (sens.psi > 45)
                wcol = ui::Color(92, 212, 255);
            else
                wcol = ui::Color::cyan();

            if (sens.flash > 0) border = ui::Color::white();
            else if (mapped[k] == selected_) border = ui::Color(92, 212, 255);
            else border = wcol;
        }

        // Draw tire block
        painter.fill_rectangle({s.wx, s.wy, 8, 24}, wcol);
        painter.draw_rectangle({s.wx, s.wy, 8, 24}, ui::Color::black());

        // Draw wheel telemetry card (74 x 58)
        painter.fill_rectangle({s.cx, s.cy, 74, 58}, ui::Color(10, 18, 26));
        painter.draw_rectangle({s.cx, s.cy, 74, 58}, border);
        painter.draw_string({static_cast<ui::Coord>(s.cx + 3), static_cast<ui::Coord>(s.cy + 3)},
                            ui::font::fixed_5x8, border, ui::Color(10, 18, 26), s.label);

        if (has) {
            const auto& sens = (*sensors_)[mapped[k]];
            std::string id_s = to_string_hex(sens.id, 8);
            std::string p_s = (sens.psi >= 0) ? (to_string_dec_int(sens.psi) + " PSI") : "-- PSI";
            std::string t_s = (sens.temp_f > -200) ? (to_string_dec_int(sens.temp_f) + " F") : "-- F";

            painter.draw_string({static_cast<ui::Coord>(s.cx + 18), static_cast<ui::Coord>(s.cy + 3)},
                                ui::font::fixed_5x8, ui::Color::light_grey(), ui::Color(10, 18, 26),
                                tpms_brand(sens.type));
            painter.draw_string({static_cast<ui::Coord>(s.cx + 4), static_cast<ui::Coord>(s.cy + 17)},
                                ui::font::fixed_5x8, ui::Color::cyan(), ui::Color(10, 18, 26), id_s);
            painter.draw_string({static_cast<ui::Coord>(s.cx + 4), static_cast<ui::Coord>(s.cy + 31)},
                                ui::font::fixed_5x8, wcol, ui::Color(10, 18, 26), p_s);
            painter.draw_string({static_cast<ui::Coord>(s.cx + 4), static_cast<ui::Coord>(s.cy + 44)},
                                ui::font::fixed_5x8, ui::Color(92, 212, 255), ui::Color(10, 18, 26), t_s);
        } else {
            painter.draw_string({static_cast<ui::Coord>(s.cx + 10), static_cast<ui::Coord>(s.cy + 24)},
                                ui::font::fixed_5x8, ui::Color(60, 80, 95), ui::Color(10, 18, 26), "WAIT...");
        }
    }
}

/* TireWatchView *********************************************************/

TireWatchView::TireWatchView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_tpms);

    add_children({
        &lbl_top,
        &field_lna,
        &field_vga,
        &field_amp,
        &rssi,
        &field_vol,
        &chassis,
        &txt_sel1,
        &txt_sel2,
        &txt_stat,
        &btn_band,
        &btn_next,
        &btn_clear,
    });

    txt_sel1.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_sel2.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_stat.set_style(ui::Theme::getInstance()->fg_green);

    btn_band.on_select = [this](ui::Button&) { cycle_band(); };
    btn_next.on_select = [this](ui::Button&) { select_next(1); };
    btn_clear.on_select = [this](ui::Button&) { clear_sensors(); };

    ensure_directory(logs_dir);
    log_file_.append(logs_dir / u"TIREWATCH.TXT");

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
    receiver_model.set_target_frequency(315000000LL);
    receiver_model.enable();

    chassis.set_data(&sensors_, selected_, current_band_tag());
    update_text();
}

const char* TireWatchView::current_band_tag() const {
    if (band_mode_ == 1) return "314.9M";
    if (band_mode_ == 2) return "315.0M";
    if (band_mode_ == 3) return "433.9M";
    return cur_433_ ? "AU 433" : "AU 315";
}

TireWatchView::~TireWatchView() {
    rtc_time::signal_tick_second -= sig_tick_;
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void TireWatchView::focus() {
    btn_band.focus();
}

bool TireWatchView::on_encoder(const ui::EncoderEvent delta) {
    select_next(delta > 0 ? 1 : -1);
    return true;
}

void TireWatchView::on_packet(const tpms::Packet& packet) {
    auto r_opt = packet.reading();
    if (!r_opt.is_valid()) return;

    const auto r = r_opt.value();
    uint32_t sid = r.id().value();
    total_rx_++;

    TireSensor* slot = nullptr;
    TireSensor* free_slot = nullptr;
    TireSensor* oldest = &sensors_[0];
    for (auto& s : sensors_) {
        if (s.used && s.id == sid) { slot = &s; break; }
        if (!s.used && !free_slot) free_slot = &s;
        if (s.used && s.age > oldest->age) oldest = &s;
    }
    if (!slot) {
        slot = free_slot ? free_slot : oldest;
        *slot = TireSensor{};
        slot->used = true;
        slot->id = sid;
    }

    slot->type = r.type();
    if (r.pressure().is_valid()) slot->psi = r.pressure().value().psi();
    if (r.temperature().is_valid()) slot->temp_f = r.temperature().value().fahrenheit();
    slot->hits++;
    slot->age = 0;
    slot->flash = 3;

    selected_ = static_cast<size_t>(slot - sensors_.data());

    std::string log_s = std::string(tpms_brand(slot->type)) + " ID:" + to_string_hex(sid, 8) +
                        " PSI:" + to_string_dec_int(slot->psi) +
                        " F:" + to_string_dec_int(slot->temp_f);
    log_file_.write_entry(packet.received_at(), log_s);

    if (portapack::persistent_memory::beep_on_packets()) {
        baseband::request_audio_beep(1100, 24000, 50);
    }

    chassis.set_data(&sensors_, selected_, current_band_tag());
    update_text();
}

void TireWatchView::on_tick_second() {
    bool changed = false;
    for (auto& s : sensors_) {
        if (!s.used) continue;
        s.age++;
        if (s.flash > 0) { s.flash--; changed = true; }
    }

    if (band_mode_ == 0) {
        if (++hop_sec_ >= 4) {
            hop_sec_ = 0;
            cur_433_ = !cur_433_;
            receiver_model.set_target_frequency(cur_433_ ? 433920000LL : 315000000LL);
            btn_band.set_text(cur_433_ ? "AUTO 433" : "AUTO 315");
            changed = true;
        }
    }

    if (changed) {
        chassis.set_data(&sensors_, selected_, current_band_tag());
        update_text();
    }
}

void TireWatchView::cycle_band() {
    band_mode_ = static_cast<uint8_t>((band_mode_ + 1) & 3u);
    if (band_mode_ == 0) {
        cur_433_ = false;
        receiver_model.set_target_frequency(315000000LL);
        btn_band.set_text("AUTO 315");
    } else if (band_mode_ == 1) {
        cur_433_ = false;
        receiver_model.set_target_frequency(314900000LL);
        btn_band.set_text("314.9M");
    } else if (band_mode_ == 2) {
        cur_433_ = false;
        receiver_model.set_target_frequency(315000000LL);
        btn_band.set_text("315.0M");
    } else {
        cur_433_ = true;
        receiver_model.set_target_frequency(433920000LL);
        btn_band.set_text("433.9M");
    }
    chassis.set_data(&sensors_, selected_, current_band_tag());
}

void TireWatchView::select_next(int32_t delta) {
    for (size_t step = 1; step <= MAX_SENSORS; ++step) {
        int32_t c = (static_cast<int32_t>(selected_) + delta * static_cast<int32_t>(step)) % static_cast<int32_t>(MAX_SENSORS);
        if (c < 0) c += static_cast<int32_t>(MAX_SENSORS);
        if (sensors_[c].used) {
            selected_ = static_cast<size_t>(c);
            break;
        }
    }
    chassis.set_data(&sensors_, selected_, current_band_tag());
    update_text();
}

void TireWatchView::clear_sensors() {
    for (auto& s : sensors_) s.used = false;
    selected_ = 0;
    total_rx_ = 0;
    chassis.set_data(&sensors_, selected_, current_band_tag());
    update_text();
}

void TireWatchView::update_text() {
    size_t cnt = 0;
    for (const auto& s : sensors_) if (s.used) cnt++;

    txt_stat.set("SENSORS:" + to_string_dec_uint(cnt, 2, '0') +
                 " RX:" + to_string_dec_uint(total_rx_, 4, '0') + " LOG:ON");

    const auto& sel = sensors_[selected_];
    if (!sel.used) {
        txt_sel1.set("TPMS WATCH: AWAITING VEHICLE");
        txt_sel2.set("ID:-------- PSI:-- F:--");
        return;
    }

    txt_sel1.set("CAR:" + std::string(tpms_brand(sel.type)) + " H:" + to_string_dec_uint(sel.hits) +
                 " AGE:" + to_string_dec_uint(sel.age) + "s");
    txt_sel2.set("ID:" + to_string_hex(sel.id, 8) +
                 " " + (sel.psi >= 0 ? to_string_dec_int(sel.psi) : "--") + "PSI " +
                 (sel.temp_f > -200 ? to_string_dec_int(sel.temp_f) : "--") + "F");
}

}  // namespace ui::external_app::tire_watch
