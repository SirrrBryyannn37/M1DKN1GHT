/*
 * M1DKN1GHT IoT Matrix RTX v1.7.1 - Calibrated 16-Ch Zigbee + LoRa + Z-Wave + OOK RTX (Plain-English UI)
 */
#include "ui_smart_audit.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace portapack;

namespace ui::external_app::smart_audit {

struct SubIotBand {
    int64_t freq_hz;
    const char* name;
    const char* desc;
};

static constexpr SubIotBand kSubBands[SUB_CH] = {
    {315000000LL, "315 OOK", "Garage / Fan / CarFob"},
    {433920000LL, "433 OOK", "Smart Plug / Door Sens"},
    {906875000LL, "LORA 20", "Meshtastic Off-Grid! "},
    {908420000LL, "Z-WAVE1", "Smart Lock / Alarm   "},
    {915000000LL, "915 MSH", "Utility Smart Meter  "},
    {916000000LL, "Z-WAVE2", "Z-Wave Plus High-Spd "},
};

static const char* level_word(uint8_t p) {
    if (p >= 65) return "BUSY! ";
    if (p >= 35) return "ACTIVE";
    return "QUIET ";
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

void SmartAuditCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{6, 9, 16};
    const ui::Color cobalt{28, 136, 255};
    const ui::Color ice{92, 212, 255};
    const ui::Color navy{10, 24, 54};
    const ui::Color border{24, 62, 136};
    const ui::Color green{0, 232, 136};
    const ui::Color red{255, 52, 64};
    const ui::Color bright{236, 244, 255};
    const ui::Color dim{112, 148, 204};
    const ui::Font& f5 = ui::font::fixed_5x8;
    const ui::Font& f8 = ui::Theme::getInstance()->fg_light->font;

    const ui::Color frame = tx_live_ ? red : cobalt;
    const ui::Color hbg = tx_live_ ? ui::Color(92, 14, 18) : navy;

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 2, r.width() - 4, r.height() - 4}, frame);
    painter.fill_rectangle({r.left() + 3, r.top() + 3, r.width() - 6, 17}, hbg);

    const char* htxt = (tab_ == MatrixTab::ZIGBEE)
                           ? "SMART HOME 1/3: ZIGBEE / THREAD"
                           : ((tab_ == MatrixTab::SUB_IOT) ? "SMART HOME 2/3: LORA / Z-WAVE / OOK"
                                                           : (tx_live_ ? "SMART HOME 3/3: SENDING OOK CODE!"
                                                                       : (armed_ ? "SMART HOME 3/3: OOK RTX [ARMED]"
                                                                                 : "SMART HOME 3/3: OOK RTX [SAFE]")));
    painter.draw_string({r.left() + 7, r.top() + 7}, f5, tx_live_ ? red : ice, hbg, htxt);

    if (tab_ == MatrixTab::ZIGBEE) {
        painter.draw_string({r.left() + 8, r.top() + 22}, f5, dim, bg,
                            "16 ZIGBEE CHANNELS (2.4G HUE/LOCKS/BULBS)");
        const ui::Rect box{r.left() + 6, r.top() + 33, r.width() - 12, 127};
        painter.fill_rectangle(box, ui::Color(8, 13, 26));
        painter.draw_rectangle(box, border);

        for (size_t i = 0; i < ZIGBEE_CH; ++i) {
            const uint8_t lv = zb_live_ ? (*zb_live_)[i] : 0;
            const uint8_t pk = zb_peak_ ? (*zb_peak_)[i] : 0;
            const ui::Coord bx = static_cast<ui::Coord>(box.left() + 5 + i * 14);
            const int16_t lh = static_cast<int16_t>((static_cast<int32_t>(lv) * 98) / 100);
            const int16_t ph = static_cast<int16_t>((static_cast<int32_t>(pk) * 98) / 100);
            const bool sel = (i == sel_idx_);

            if (sel) painter.fill_rectangle({bx - 1, box.top() + 2, 12, 113}, ui::Color(14, 34, 74));
            if (lh > 0) {
                const ui::Color c = (lv >= 65) ? red : ((lv >= 35) ? ice : cobalt);
                painter.fill_rectangle({bx, static_cast<ui::Coord>(box.bottom() - 16 - lh), 10, lh}, c);
            }
            if (ph > 2) {
                painter.fill_rectangle({bx, static_cast<ui::Coord>(box.bottom() - 16 - ph), 10, 2}, bright);
            }
            if ((i & 1u) == 0u || sel) {
                char chn[6];
                std::snprintf(chn, sizeof(chn), "%u", static_cast<unsigned>(11 + i));
                painter.draw_string({bx, static_cast<ui::Coord>(box.bottom() - 12)}, f5,
                                    sel ? green : dim, ui::Color(8, 13, 26), chn);
            }
        }

        const size_t s = sel_idx_ % ZIGBEE_CH;
        const uint32_t fmhz = static_cast<uint32_t>(2405 + s * 5);
        const uint8_t lv = zb_live_ ? (*zb_live_)[s] : 0;
        const uint8_t pk = zb_peak_ ? (*zb_peak_)[s] : 0;
        const ui::Rect card{r.left() + 6, r.top() + 164, r.width() - 12, 54};
        painter.fill_rectangle(card, navy);
        painter.draw_rectangle(card, border);
        char l1[48], l2[48];
        std::snprintf(l1, sizeof(l1), "CH%u (%lu MHz) %2u%% PK:%2u%% [%s]",
                      static_cast<unsigned>(11 + s), static_cast<unsigned long>(fmhz),
                      static_cast<unsigned>(lv), static_cast<unsigned>(pk), level_word(lv));
        const char* role = (s == 0 || s == 4 || s == 9 || s == 14)
                               ? "MOST COMMON: HUE / SMARTTHINGS / THREAD"
                               : "SMART LOCK / BULB / MOTION SENSOR CH";
        std::snprintf(l2, sizeof(l2), "%s", role);
        painter.draw_string({card.left() + 6, card.top() + 6}, f5, (lv >= 65) ? red : ice, navy, l1);
        painter.draw_string({card.left() + 6, card.top() + 22}, f5, bright, navy, l2);
        painter.draw_string({card.left() + 6, card.top() + 38}, f5, green, navy, "WHEEL=PICK CH | [SUBIOT]=LORA/ZWAVE");
    } else if (tab_ == MatrixTab::SUB_IOT) {
        for (size_t i = 0; i < SUB_CH; ++i) {
            const ui::Coord y = static_cast<ui::Coord>(r.top() + 26 + i * 26);
            const bool sel = (i == (sel_idx_ % SUB_CH));
            const bool cur = (i == (scan_idx_ % SUB_CH));
            const uint8_t lv = sub_live_ ? (*sub_live_)[i] : 0;
            const uint8_t pk = sub_peak_ ? (*sub_peak_)[i] : 0;
            const ui::Color rbg = sel ? ui::Color(14, 34, 74) : ui::Color(10, 16, 30);

            painter.fill_rectangle({r.left() + 6, y, r.width() - 12, 24}, rbg);
            painter.draw_rectangle({r.left() + 6, y, r.width() - 12, 24}, sel ? ice : border);
            if (cur) painter.fill_rectangle({r.left() + 6, y + 2, 3, 20}, green);

            painter.draw_string({r.left() + 12, y + 3}, f5, sel ? ice : bright, rbg, kSubBands[i].name);
            painter.draw_string({r.left() + 56, y + 3}, f5, dim, rbg, kSubBands[i].desc);

            const ui::Dim bw = 136;
            painter.fill_rectangle({r.left() + 12, y + 14, bw, 6}, bg);
            const ui::Dim lp = static_cast<ui::Dim>((static_cast<uint32_t>(lv) * bw) / 100u);
            if (lp > 0) painter.fill_rectangle({r.left() + 12, y + 14, lp, 6}, (lv >= 65) ? red : ((lv >= 35) ? ice : cobalt));
            char ps[20];
            std::snprintf(ps, sizeof(ps), "%2u%% %s", static_cast<unsigned>(lv), (lv >= 65) ? "HOT" : ((pk >= 35) ? "ACT" : "LOW"));
            painter.draw_string({r.left() + 154, y + 13}, f5, (lv >= 65) ? red : ice, rbg, ps);
        }
        painter.draw_string({r.left() + 8, r.top() + 188}, f5, green, bg,
                            "ANTENNA: SHORT (~3in) FOR 906-916M");
        painter.draw_string({r.left() + 8, r.top() + 202}, f5, bright, bg,
                            "TAP [OOKRTX] TO SEND OWN PLUG/GATE CODE");
    } else {
        const ui::Rect card{r.left() + 8, r.top() + 26, r.width() - 16, 114};
        painter.fill_rectangle(card, ui::Color(10, 16, 30));
        painter.draw_rectangle(card, tx_live_ ? red : ice);

        painter.draw_string({card.left() + 8, card.top() + 6}, f5, dim, ui::Color(10, 16, 30),
                            "24-BIT SMART PLUG / GATE CODE:");
        char cstr[24];
        std::snprintf(cstr, sizeof(cstr), "0x%06lX", static_cast<unsigned long>(ook_code_ & 0xFFFFFFu));
        painter.draw_string({card.left() + 12, card.top() + 22}, f8, tx_live_ ? red : ice, ui::Color(10, 16, 30), cstr);

        char fstr[42];
        std::snprintf(fstr, sizeof(fstr), "FREQ:%s MHz ISM | SENT:%lu",
                      ook_433_ ? "433.92" : "315.00",
                      static_cast<unsigned long>(tx_cnt_));
        painter.draw_string({card.left() + 8, card.top() + 46}, f5, bright, ui::Color(10, 16, 30), fstr);

        // Visual 24-bit OOK Pulse Diagram
        for (int b = 0; b < 24; ++b) {
            const bool one = ((ook_code_ >> (23 - b)) & 1u) != 0;
            const ui::Coord px = static_cast<ui::Coord>(card.left() + 10 + b * 8);
            const ui::Coord py = static_cast<ui::Coord>(card.top() + 66);
            painter.fill_rectangle({px, py, one ? 6 : 2, 16}, tx_live_ ? red : (one ? ice : cobalt));
            painter.fill_rectangle({px, static_cast<ui::Coord>(py + 16), 8, 2}, border);
        }
        painter.draw_string({card.left() + 8, card.top() + 92}, f5, green, ui::Color(10, 16, 30),
                            "WHEEL=CHANGE CODE | [433M]=SWITCH BAND");

        const ui::Rect gbox{r.left() + 8, r.top() + 148, r.width() - 16, 68};
        painter.fill_rectangle(gbox, navy);
        painter.draw_rectangle(gbox, armed_ ? red : border);
        painter.draw_string({gbox.left() + 8, gbox.top() + 6}, f5, armed_ ? red : green, navy,
                            armed_ ? "ARMED! TAP [TX] OR [+1TX] TO SEND"
                                   : "STEP 1: PICK 315/433M + CODE");
        painter.draw_string({gbox.left() + 8, gbox.top() + 22}, f5, bright, navy,
                            "STEP 2: TAP [ARM?] TO UNLOCK TX");
        painter.draw_string({gbox.left() + 8, gbox.top() + 36}, f5, ice, navy,
                            "STEP 3: [TX]=SEND | [+1TX]=NEXT CODE");
        painter.draw_string({gbox.left() + 8, gbox.top() + 50}, f5, dim, navy,
                            "USE ONLY ON YOUR OWN SMART PLUGS!");
    }

    char gline[64];
    if (has_gps_) {
        char la[14]{}, lo[14]{};
        fmt_deg(lat_, la, sizeof(la), 3);
        fmt_deg(lon_, lo, sizeof(lo), 3);
        std::snprintf(gline, sizeof(gline), "%s:%s,%s | [LOG]=SAVE", live_gps_ ? "GPS" : "HOM", la, lo);
    } else {
        std::snprintf(gline, sizeof(gline), "BANDGUARD ON | LOG:/LOGS/IOT_AUDIT");
    }
    painter.draw_string({r.left() + 8, r.top() + 224}, f5, has_gps_ ? green : dim, bg, gline);
    painter.draw_string({r.left() + 8, r.top() + 239}, f5, err_ ? red : ice, bg, status_);
}

SmartAuditView::SmartAuditView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_tab, &btn_act1, &btn_act2, &btn_arm, &btn_tx});

    btn_tab.on_select = [this](ui::Button&) {
        if (tx_live_) enter_rx();
        tab_ = static_cast<MatrixTab>((static_cast<uint8_t>(tab_) + 1u) % 3u);
        scan_idx_ = 0;
        sel_idx_ = 0;
        if (tab_ != MatrixTab::OOK_RTX) tune_current();
        update_buttons();
        refresh();
    };
    btn_act1.on_select = [this](ui::Button&) {
        if (tab_ == MatrixTab::OOK_RTX) {
            ook_433_ = !ook_433_;
            status_err_ = false;
            status_str_ = ook_433_ ? "OOK FREQ -> 433.92 MHz ISM" : "OOK FREQ -> 315.00 MHz ISM";
            update_buttons();
            refresh();
        } else {
            save_csv();
        }
    };
    btn_act2.on_select = [this](ui::Button&) {
        if (tab_ == MatrixTab::OOK_RTX) {
            fire_ook_tx(1);
        } else {
            zb_peak_.fill(0);
            sub_peak_.fill(0);
            status_err_ = false;
            status_str_ = "PEAKS CLEARED";
            refresh();
        }
    };
    btn_arm.on_select = [this](ui::Button&) { toggle_arm(); };
    btn_tx.on_select = [this](ui::Button&) {
        if (tab_ != MatrixTab::OOK_RTX) {
            tab_ = MatrixTab::OOK_RTX;
            update_buttons();
            status_err_ = false;
            status_str_ = "OOK RTX: TAP [ARM?] THEN [TX]";
            refresh();
        } else {
            fire_ook_tx(0);
        }
    };

    load_home_gps();
    update_buttons();
    enter_rx();
}

SmartAuditView::~SmartAuditView() {
    baseband::spectrum_streaming_stop();
    transmitter_model.disable();
    receiver_model.disable();
    baseband::shutdown();
}

void SmartAuditView::focus() { btn_tab.focus(); }

bool SmartAuditView::on_encoder(const ui::EncoderEvent delta) {
    if (tab_ == MatrixTab::OOK_RTX) {
        ook_code_ = (ook_code_ + static_cast<uint32_t>(delta)) & 0xFFFFFFu;
    } else if (tab_ == MatrixTab::ZIGBEE) {
        sel_idx_ = (delta > 0) ? ((sel_idx_ + 1) % ZIGBEE_CH) : ((sel_idx_ == 0) ? (ZIGBEE_CH - 1) : (sel_idx_ - 1));
    } else {
        sel_idx_ = (delta > 0) ? ((sel_idx_ + 1) % SUB_CH) : ((sel_idx_ == 0) ? (SUB_CH - 1) : (sel_idx_ - 1));
    }
    refresh();
    return true;
}

void SmartAuditView::load_home_gps() {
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

void SmartAuditView::enter_rx() {
    baseband::spectrum_streaming_stop();
    transmitter_model.disable();
    receiver_model.disable();
    baseband::shutdown();
    tx_live_ = false;
    fifo_ = nullptr;

    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(8000000);
    receiver_model.set_baseband_bandwidth(2500000);
    receiver_model.set_lna(24);
    receiver_model.set_vga(20);
    receiver_model.set_rf_amp(false);
    baseband::set_sample_rate(2000000, OversampleRate::x4);
    receiver_model.enable();
    baseband::spectrum_streaming_start();
    tune_current();
    refresh();
}

void SmartAuditView::tune_current() {
    dwell_ = 0;
    if (tab_ == MatrixTab::ZIGBEE) {
        int64_t f = 2405000000LL + static_cast<int64_t>(scan_idx_ % ZIGBEE_CH) * 5000000LL;
        receiver_model.set_target_frequency(f);
    } else if (tab_ == MatrixTab::SUB_IOT) {
        receiver_model.set_target_frequency(kSubBands[scan_idx_ % SUB_CH].freq_hz);
    } else {
        receiver_model.set_target_frequency(ook_433_ ? 433920000LL : 315000000LL);
    }
}

void SmartAuditView::fire_ook_tx(int32_t delta) {
    const int64_t f = ook_433_ ? 433920000LL : 315000000LL;
    const auto blk = radio::tx_block_reason(f);
    if (blk != radio::ghost::Block::None) {
        status_err_ = true;
        status_str_ = (blk == radio::ghost::Block::ProtectedBand) ? "BLOCKED BY BANDGUARD"
                                                                  : "SAFE LOCKED -> TAP [ARM?] FIRST";
        refresh();
        return;
    }

    if (delta != 0) ook_code_ = (ook_code_ + static_cast<uint32_t>(delta)) & 0xFFFFFFu;

    baseband::spectrum_streaming_stop();
    receiver_model.disable();
    baseband::shutdown();
    fifo_ = nullptr;

    baseband::run_image(portapack::spi_flash::image_tag_ook);
    ook_data_.frequency = f;
    ook_data_.sample_rate = 2280000U;
    ook_data_.symbol_rate = 2857;
    ook_data_.repeat = 6;
    ook_data_.pause_symbol_duration = 24;
    ook_data_.payload.clear();
    ook_data_.payload.reserve(100);
    for (int bit = 23; bit >= 0; --bit) {
        const bool one = ((ook_code_ >> bit) & 1u) != 0;
        ook_data_.payload += one ? "1110" : "1000";
    }
    ook_data_.payload += "1000";

    tx_live_ = true;
    start_ook_file_tx(ook_data_);
    if (!radio::tx_active()) {
        enter_rx();
        status_err_ = true;
        status_str_ = "TX REFUSED BY INTERLOCK";
        refresh();
        return;
    }
    tx_cnt_++;
    status_err_ = false;
    status_str_ = (delta != 0) ? "SENDING NEXT CODE (+1)..." : "SENDING OOK CODE BURST...";
    refresh();
}

void SmartAuditView::toggle_arm() {
    if (tx_live_) enter_rx();
    if (radio::tx_armed()) {
        radio::tx_disarm();
        status_err_ = false;
        status_str_ = "DISARMED -> SAFE LISTEN ONLY";
    } else if (!radio::tx_flag_present()) {
        status_err_ = true;
        status_str_ = "NEED /SETTINGS/TX_ARM.FLAG";
    } else {
        radio::tx_arm();
        status_err_ = !radio::tx_armed();
        status_str_ = radio::tx_armed() ? "TX ARMED -> TAP [TX] TO SEND" : "ARM REFUSED";
    }
    update_buttons();
    refresh();
}

void SmartAuditView::on_spectrum(const ChannelSpectrum* sp) {
    if (!sp || tab_ == MatrixTab::OOK_RTX) return;
    if (++dwell_ < 2) return;

    uint8_t mx = 0;
    for (size_t i = 4; i < 96; ++i) {
        if (sp->db[i] > mx) mx = sp->db[i];
    }
    for (size_t i = 160; i < 252; ++i) {
        if (sp->db[i] > mx) mx = sp->db[i];
    }
    int32_t pct = ((static_cast<int32_t>(mx) - 80) * 100) / 155;
    if (pct < 4) pct = 4;
    if (pct > 99) pct = 99;
    const uint8_t p8 = static_cast<uint8_t>(pct);

    if (tab_ == MatrixTab::ZIGBEE) {
        zb_live_[scan_idx_] = p8;
        if (p8 > zb_peak_[scan_idx_]) zb_peak_[scan_idx_] = p8;
        scan_idx_ = (scan_idx_ + 1) % ZIGBEE_CH;
    } else {
        sub_live_[scan_idx_] = p8;
        if (p8 > sub_peak_[scan_idx_]) sub_peak_[scan_idx_] = p8;
        scan_idx_ = (scan_idx_ + 1) % SUB_CH;
    }
    tune_current();
    refresh();
}

void SmartAuditView::save_csv() {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/IOT_AUDIT.CSV").is_valid()) {
        char sla[16] = "0", slo[16] = "0";
        if (has_live_gps_ || has_home_gps_) {
            fmt_deg(my_lat_, sla, sizeof(sla), 5);
            fmt_deg(my_lon_, slo, sizeof(slo), 5);
        }
        char row[144];
        if (tab_ == MatrixTab::ZIGBEE) {
            size_t s = sel_idx_ % ZIGBEE_CH;
            std::snprintf(row, sizeof(row), "ZIGBEE,CH%u,%lu,%u,%u,%s,%s\r\n",
                          static_cast<unsigned>(11 + s),
                          static_cast<unsigned long>(2405000000UL + s * 5000000UL),
                          static_cast<unsigned>(zb_live_[s]),
                          static_cast<unsigned>(zb_peak_[s]), sla, slo);
        } else {
            size_t s = sel_idx_ % SUB_CH;
            std::snprintf(row, sizeof(row), "SUB_IOT,%s,%ld,%u,%u,%s,%s\r\n",
                          kSubBands[s].name,
                          static_cast<long>(kSubBands[s].freq_hz),
                          static_cast<unsigned>(sub_live_[s]),
                          static_cast<unsigned>(sub_peak_[s]), sla, slo);
        }
        f.write(row, std::strlen(row));
        status_err_ = false;
        status_str_ = "SAVED -> /LOGS/IOT_AUDIT.CSV";
    } else {
        status_err_ = true;
        status_str_ = "SD LOG ERROR";
    }
    refresh();
}

void SmartAuditView::on_gps(const GPSPosDataMessage& msg) {
    if (msg.lat != 0.0f || msg.lon != 0.0f) {
        my_lat_ = msg.lat; my_lon_ = msg.lon; has_live_gps_ = true;
        refresh();
    }
}

void SmartAuditView::update_buttons() {
    if (tab_ == MatrixTab::ZIGBEE) {
        btn_tab.set_text("SUBIOT");
        btn_act1.set_text("LOG");
        btn_act2.set_text("CLR");
        btn_tx.set_text("RTX");
    } else if (tab_ == MatrixTab::SUB_IOT) {
        btn_tab.set_text("OOKRTX");
        btn_act1.set_text("LOG");
        btn_act2.set_text("CLR");
        btn_tx.set_text("RTX");
    } else {
        btn_tab.set_text("ZIGBEE");
        btn_act1.set_text(ook_433_ ? "433M" : "315M");
        btn_act2.set_text("+1TX");
        btn_tx.set_text("TX");
    }
    btn_arm.set_text(radio::tx_armed() ? "SAFE" : "ARM?");
}

void SmartAuditView::refresh() {
    canvas.set_state(tab_, scan_idx_, sel_idx_,
                     &zb_live_, &zb_peak_, &sub_live_, &sub_peak_,
                     ook_code_, ook_433_, tx_live_, radio::tx_armed(), tx_cnt_,
                     has_live_gps_ || has_home_gps_, has_live_gps_, my_lat_, my_lon_,
                     status_str_.c_str(), status_err_);
}

}  // namespace ui::external_app::smart_audit
