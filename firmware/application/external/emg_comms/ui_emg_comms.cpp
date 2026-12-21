/*
 * M1DKN1GHT EmgComms - 2-Way Emergency Voice PTT & Off-Grid APRS Text Implementation
 */
#include "ui_emg_comms.hpp"

#include "aprs.hpp"
#include "audio.hpp"
#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "portapack_hal.hpp"
#include "radio.hpp"
#include "string_format.hpp"

using namespace portapack;

namespace ui::external_app::emg_comms {

static constexpr VoiceCh kVoiceChs[7] = {
    {"FRS/GMRS Ch1 462.5625 NFM", 462562500LL, false},
    {"FRS/GMRS Ch3 462.6125 333", 462612500LL, false},
    {"GMRS Ch20    462.6750 EMG", 462675000LL, false},
    {"MURS Ch1     151.8200 VHF", 151820000LL, false},
    {"2m Ham Call  146.5200 NFM", 146520000LL, false},
    {"70cm Call    446.0000 NFM", 446000000LL, false},
    {"CB Ch9 Road  27.0650  AM ", 27065000LL,  true},
};

static constexpr const char* kCrisisMsgs[6] = {
    "MAYDAY EMERGENCY NEED HELP",
    "MEDICAL EMERGENCY SEND EMS",
    "TRAPPED NEED RESCUE SAR",
    "ALL OK SAFE AT LOCATION",
    "NEED WATER POWER SHELTER",
    "GRID DOWN CHECK-IN QRV",
};

static constexpr uint32_t kMicRate = 1536000U;

void CommsHudWidget::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg = tx_live_ ? ui::Color(46, 12, 8) : ui::Color(6, 9, 16);
    const ui::Color border = tx_live_ ? ui::Color(255, 56, 44) : ui::Color(232, 132, 0);
    const ui::Color gold{92, 212, 255};
    const ui::Color bright{236, 244, 255};
    const ui::Color dim{112, 148, 204};
    const ui::Color green{0, 224, 128};
    const ui::Color red{255, 60, 48};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 1, r.width() - 4, r.height() - 2}, border);

    // Header
    const ui::Color hdr_bg = tx_live_ ? ui::Color(196, 24, 18) : ui::Color(10, 24, 54);
    const ui::Style hdr_st{ui::font::fixed_8x16, hdr_bg, tx_live_ ? ui::Color::white() : gold};
    painter.fill_rectangle({r.left() + 3, r.top() + 2, r.width() - 6, 18}, hdr_bg);
    painter.draw_string({r.left() + 6, r.top() + 3}, hdr_st,
                        tx_live_    ? "!! TRANSMITTING ON AIR !!"
                        : text_mode_ ? "M1DKN1GHT // 2-WAY APRS MSG"
                                     : "M1DKN1GHT // 2-WAY VOICE  ");

    const ui::Style st_gold{ui::font::fixed_8x16, bg, gold};
    const ui::Style st_sm{ui::font::fixed_5x8, bg, bright};
    const ui::Style st_dim{ui::font::fixed_5x8, bg, dim};
    const ui::Style st_stat{ui::font::fixed_5x8, bg, status_err_ ? red : (tx_live_ ? ui::Color(92, 212, 255) : green)};

    // Active channel / status
    painter.draw_string({r.left() + 8, r.top() + 24}, st_sm,
                        text_mode_ ? "APRS 144.390 MHz (US 50-STATE 1200b)" : ch_name_);
    painter.draw_string({r.left() + 8, r.top() + 36}, st_stat, status_);

    // Armed & GPS bar
    const bool armed = radio::tx_armed();
    const ui::Style st_arm{ui::font::fixed_5x8, bg, armed ? red : green};
    std::string meta = std::string(armed ? "[ARMED]" : "[SAFE] ") +
                       " RF:" + to_string_dec_int(db_, 3) + "dB " +
                       "RX:" + to_string_dec_uint(rx_cnt_) + " TX:" + to_string_dec_uint(tx_cnt_);
    painter.draw_string({r.left() + 8, r.top() + 49}, st_arm, meta);

    if (has_gps_) {
        std::string gs = "GPS LOCK: " + to_string_dec_int(static_cast<int32_t>(lat_ * 1000)) + "m / " +
                         to_string_dec_int(static_cast<int32_t>(lon_ * 1000)) + "m (AUTO-TAGGED)";
        painter.draw_string({r.left() + 8, r.top() + 61}, st_sm, gs);
    } else {
        painter.draw_string({r.left() + 8, r.top() + 61}, st_dim,
                            "GPS: NO FIX (ATTACH BRIDGE FOR COORDS)");
    }

    // Active Outgoing Emergency Message Template Box (y+74..y+112)
    painter.draw_rectangle({r.left() + 8, r.top() + 74, r.width() - 16, 36}, ui::Color(24, 62, 136));
    painter.draw_string({r.left() + 12, r.top() + 78}, st_dim, "OUTGOING EMERGENCY MESSAGE (MSG >):");
    painter.draw_string({r.left() + 12, r.top() + 92}, st_gold, std::string(msg_tpl_).substr(0, 26));

    // Live Incoming / Outgoing Message Inbox (y+116..y+198)
    const ui::Rect ib{r.left() + 8, r.top() + 116, r.width() - 16, 82};
    painter.fill_rectangle(ib, ui::Color(10, 16, 30));
    painter.draw_rectangle(ib, ui::Color(24, 62, 136));
    const ui::Style ib_hdr{ui::font::fixed_5x8, ui::Color(10, 16, 30), gold};
    const ui::Style ib_txt{ui::font::fixed_5x8, ui::Color(10, 16, 30), bright};
    painter.draw_string({ib.left() + 4, ib.top() + 3}, ib_hdr, "LIVE EMERGENCY MESSAGE LOG (/LOGS/EMG):");
    for (size_t i = 0; i < 4; ++i) {
        if (!inbox_[i].empty()) {
            painter.draw_string({ib.left() + 4, static_cast<ui::Coord>(ib.top() + 16 + i * 15)},
                                ib_txt, inbox_[i].substr(0, 42));
        }
    }

    // Operational reality reminder
    painter.draw_string({r.left() + 8, r.top() + 204}, st_dim,
                        "VOICE: PTT CALL (HEADSET/MIC) | TEXT: SEND TX");
    painter.draw_string({r.left() + 8, r.top() + 216}, st_dim,
                        "PC MESH CHAT: ops emg (:8796) | 10mW LOS RF");
}

EmgCommsView::EmgCommsView(ui::NavigationView& nav)
    : nav_{nav} {
    ui::OptionsField::options_t opts;
    opts.reserve(kNumVoice);
    for (size_t i = 0; i < kNumVoice; ++i) {
        opts.push_back({kVoiceChs[i].name, static_cast<int32_t>(i)});
    }
    field_ch.set_options(opts);

    add_children({
        &field_mode,
        &field_lna,
        &field_vga,
        &field_vol,
        &rssi,
        &field_ch,
        &btn_ptt,
        &btn_msg_next,
        &btn_send,
        &hud,
    });

    field_mode.on_change = [this](size_t, ui::OptionsField::value_t v) {
        if (tx_live_) {
            if (text_mode_) finish_aprs_tx();
            else toggle_voice_ptt();
        }
        text_mode_ = (v != 0);
        if (text_mode_) {
            enter_aprs_rx();
        } else {
            enter_voice_rx();
        }
    };

    field_ch.on_change = [this](size_t, ui::OptionsField::value_t v) {
        ch_idx_ = static_cast<size_t>(v);
        if (!text_mode_ && !tx_live_) {
            enter_voice_rx();
        }
    };

    btn_ptt.on_select = [this](ui::Button&) {
        if (text_mode_) {
            text_mode_ = false;
            field_mode.set_by_value(0);
            enter_voice_rx();
        }
        toggle_voice_ptt();
    };

    btn_msg_next.on_select = [this](ui::Button&) {
        msg_idx_ = (msg_idx_ + 1) % kNumMsgs;
        refresh_hud();
    };

    btn_send.on_select = [this](ui::Button&) {
        if (!text_mode_) {
            text_mode_ = true;
            field_mode.set_by_value(1);
        }
        send_aprs_emergency_msg();
    };

    push_inbox("READY: 2-WAY VOICE + 144.390 APRS");
    enter_voice_rx();
}

EmgCommsView::~EmgCommsView() {
    audio::input::stop();
    audio::output::stop();
    transmitter_model.disable();
    receiver_model.disable();
    baseband::shutdown();
}

void EmgCommsView::focus() {
    btn_ptt.focus();
}

void EmgCommsView::enter_voice_rx() {
    tx_live_ = false;
    btn_ptt.set_text("PTT CALL");
    audio::input::stop();
    transmitter_model.disable();
    baseband::shutdown();

    const auto& ch = kVoiceChs[ch_idx_ < kNumVoice ? ch_idx_ : 0];
    baseband::run_image(ch.is_am ? portapack::spi_flash::image_tag_am_audio
                                 : portapack::spi_flash::image_tag_nfm_audio);
    receiver_model.set_modulation(ch.is_am ? ReceiverModel::Mode::AMAudio
                                           : ReceiverModel::Mode::NarrowbandFMAudio);
    receiver_model.set_hidden_offset(0);
    receiver_model.set_sampling_rate(3072000);
    receiver_model.set_baseband_bandwidth(1750000);
    if (ch.is_am) {
        receiver_model.set_am_configuration(0, AMConfigureMessage::Zoom_waterfall::ZOOM_x_1);
    } else {
        receiver_model.set_nbfm_configuration(0);
    }
    receiver_model.set_target_frequency(ch.freq_hz);
    receiver_model.enable();
    baseband::set_audio_ddc_frequency(0);
    audio::output::start();
    audio::output::unmute();

    status_err_ = false;
    status_str_ = "VOICE RX LIVE // TAP PTT TO CALL";
    refresh_hud();
}

void EmgCommsView::toggle_voice_ptt() {
    if (tx_live_) {
        // Stop TX and return immediately to RX listen
        enter_voice_rx();
        return;
    }

    const auto& ch = kVoiceChs[ch_idx_ < kNumVoice ? ch_idx_ : 0];
    const auto blk = radio::tx_block_reason(ch.freq_hz);
    if (blk != radio::ghost::Block::None) {
        status_err_ = true;
        status_str_ = "PTT BLOCKED: [SAFE] (USE txarm TO CALL)";
        refresh_hud();
        return;
    }

    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_mic_tx);
    audio::input::start(1, false);
    portapack::pin_i2s0_rx_sda.mode(3);

    transmitter_model.set_sampling_rate(kMicRate);
    transmitter_model.set_baseband_bandwidth(1750000);
    transmitter_model.set_target_frequency(ch.freq_hz);
    baseband::set_audiotx_config(
        kMicRate / 20,
        ch.is_am ? 0 : 5000U,
        1.5f,
        8,
        8,
        0,
        ch.is_am,
        false,
        false,
        false);
    transmitter_model.enable();

    if (!radio::tx_active()) {
        status_err_ = true;
        status_str_ = "PTT BLOCKED BY INTERLOCK [SAFE]";
        enter_voice_rx();
        return;
    }

    tx_live_ = true;
    ++tx_cnt_;
    btn_ptt.set_text("END CALL");
    status_err_ = false;
    status_str_ = "ON AIR! SPEAK INTO MIC -> TAP END CALL";
    log_msg("VOICE_TX", ch.name);
    refresh_hud();
}

void EmgCommsView::enter_aprs_rx() {
    tx_live_ = false;
    audio::input::stop();
    audio::output::stop();
    transmitter_model.disable();
    receiver_model.disable();
    baseband::shutdown();

    baseband::run_image(portapack::spi_flash::image_tag_aprs_rx);
    receiver_model.set_modulation(ReceiverModel::Mode::NarrowbandFMAudio);
    receiver_model.set_sampling_rate(3072000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_target_frequency(144390000LL);  // US 50-state APRS
    receiver_model.enable();
    baseband::set_aprs(1200);

    status_err_ = false;
    status_str_ = "APRS 144.390 RX INBOX ACTIVE (50-US)";
    refresh_hud();
}

void EmgCommsView::send_aprs_emergency_msg() {
    if (tx_live_) return;
    static constexpr int64_t kAprsFreq = 144390000LL;
    const auto blk = radio::tx_block_reason(kAprsFreq);
    if (blk != radio::ghost::Block::None) {
        status_err_ = true;
        status_str_ = "MSG TX BLOCKED: [SAFE] (USE txarm)";
        refresh_hud();
        return;
    }

    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_afsk);

    std::string payload = std::string(":ALL      :") + kCrisisMsgs[msg_idx_ % kNumMsgs];
    if (has_gps_) {
        payload += " GPS:" + to_string_dec_int(static_cast<int32_t>(my_lat_ * 1000)) +
                   "," + to_string_dec_int(static_cast<int32_t>(my_lon_ * 1000));
    }

    aprs::make_aprs_frame("M1DKNT", 9, "APZ001", 0, payload, "WIDE1-1,WIDE2-1");
    transmitter_model.set_sampling_rate(AFSK_TX_SAMPLERATE);
    transmitter_model.set_baseband_bandwidth(1750000);
    transmitter_model.set_target_frequency(kAprsFreq);
    transmitter_model.enable();

    if (!radio::tx_active()) {
        status_err_ = true;
        status_str_ = "MSG TX BLOCKED BY INTERLOCK [SAFE]";
        enter_aprs_rx();
        return;
    }

    tx_live_ = true;
    ++tx_cnt_;
    baseband::set_afsk_data(AFSK_TX_SAMPLERATE / 1200, 1200, 2200, 1, 10000, 8);
    status_err_ = false;
    status_str_ = "TX APRS 144.390: " + std::string(kCrisisMsgs[msg_idx_ % kNumMsgs]).substr(0, 20);
    push_inbox("TX> " + std::string(kCrisisMsgs[msg_idx_ % kNumMsgs]));
    log_msg("APRS_TX", payload);
    refresh_hud();
}

void EmgCommsView::finish_aprs_tx() {
    transmitter_model.disable();
    tx_live_ = false;
    status_err_ = false;
    status_str_ = "APRS EMERGENCY MSG SENT -> RX INBOX";
    enter_aprs_rx();
}

void EmgCommsView::push_inbox(const std::string& line) {
    for (size_t i = 0; i < 3; ++i) inbox_[i] = inbox_[i + 1];
    inbox_[3] = line;
}

void EmgCommsView::log_msg(const std::string& dir, const std::string& body) {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/EMG_MESSAGES.TXT").is_valid()) {
        std::string row = dir + " | " + body + "\r\n";
        f.write(row.data(), row.size());
    }
}

void EmgCommsView::on_aprs_packet(aprs::APRSPacket pkt) {
    ++rx_cnt_;
    std::string line = "RX< " + pkt.get_source_formatted() + ": " + pkt.get_stream_text();
    push_inbox(line);
    log_msg("APRS_RX", line);
    status_err_ = false;
    status_str_ = "NEW MSG FROM " + pkt.get_source_formatted();
    refresh_hud();
}

void EmgCommsView::refresh_hud() {
    hud.set_state(text_mode_, tx_live_, has_gps_, my_lat_, my_lon_, last_db_,
                  kVoiceChs[ch_idx_ < kNumVoice ? ch_idx_ : 0].name,
                  kCrisisMsgs[msg_idx_ % kNumMsgs],
                  status_str_.c_str(), status_err_, inbox_, rx_cnt_, tx_cnt_);
}

}  // namespace ui::external_app::emg_comms
