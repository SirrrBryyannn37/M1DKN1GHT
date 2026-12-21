/*
 * ARMED-GHOST-v8 GhostSpec - Live 2D Color Waterfall & Multi-Mode Audio Implementation
 */
#include "ui_ghost_spec.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "portapack.hpp"
#include "string_format.hpp"

using namespace portapack;

namespace ui::external_app::ghost_spec {

static constexpr GhostBandPreset kBandPresets[12] = {
    {"Air Guard 121.5", 121500000LL, ReceiverModel::Mode::AMAudio, 2000000},
    {"Air UNICOM 1228", 122800000LL, ReceiverModel::Mode::AMAudio, 2000000},
    {"Air Tower 118.3", 118300000LL, ReceiverModel::Mode::AMAudio, 2000000},
    {"NOAA WX 162.55 ", 162550000LL, ReceiverModel::Mode::NarrowbandFMAudio, 2000000},
    {"Marine CH16 VHF", 156800000LL, ReceiverModel::Mode::NarrowbandFMAudio, 2000000},
    {"FRS/GMRS CH1   ", 462562500LL, ReceiverModel::Mode::NarrowbandFMAudio, 2000000},
    {"MURS VHF 151.82", 151820000LL, ReceiverModel::Mode::NarrowbandFMAudio, 2000000},
    {"FM Radio 98.5  ", 98500000LL, ReceiverModel::Mode::WidebandFMAudio, 2000000},
    {"433.9M SubGHz  ", 433920000LL, ReceiverModel::Mode::SpectrumAnalysis, 2000000},
    {"915M ISM Spec  ", 915000000LL, ReceiverModel::Mode::SpectrumAnalysis, 10000000},
    {"2.4G WiFi/Cam  ", 2437000000LL, ReceiverModel::Mode::SpectrumAnalysis, 20000000},
    {"5.8G FPV/Drone ", 5800000000LL, ReceiverModel::Mode::SpectrumAnalysis, 20000000},
};

GhostSpecView::GhostSpecView(ui::NavigationView& nav)
    : nav_{nav} {
    ui::OptionsField::options_t opts;
    opts.reserve(NUM_PRESETS);
    for (size_t i = 0; i < NUM_PRESETS; ++i) {
        opts.push_back({kBandPresets[i].name, static_cast<int32_t>(i)});
    }
    field_preset.set_options(opts);

    add_children({
        &field_mod,
        &field_frequency,
        &field_amp,
        &field_lna,
        &field_vga,
        &rssi,
        &channel,
        &audio_bar,
        &field_volume,
        &field_preset,
        &lbl_sq,
        &field_squelch,
        &field_span,
        &btn_prev,
        &btn_next,
        &txt_banner,
        &waterfall,
    });

    lbl_sq.set_style(ui::Theme::getInstance()->fg_light);
    txt_banner.set_style(ui::Theme::getInstance()->fg_cyan);

    field_mod.on_change = [this](size_t, ui::OptionsField::value_t v) {
        apply_modulation(static_cast<ReceiverModel::Mode>(v));
    };

    field_preset.on_change = [this](size_t, ui::OptionsField::value_t v) {
        apply_preset(static_cast<size_t>(v));
    };

    field_squelch.set_value(receiver_model.squelch_level());
    field_squelch.on_change = [this](int32_t v) {
        receiver_model.set_squelch_level(v);
        receiver_model.set_am_squelch_level(v);
    };

    field_span.set_selected_index(2, false);  // 10M default
    field_span.on_change = [this](size_t, ui::OptionsField::value_t bw) {
        apply_spec_span(static_cast<uint32_t>(bw));
    };

    btn_prev.on_select = [this](ui::Button&) { step_preset(-1); };
    btn_next.on_select = [this](ui::Button&) { step_preset(1); };

    waterfall.on_select = [this](int32_t offset) {
        field_frequency.set_value(
            field_frequency.value() + offset * receiver_model.frequency_step());
    };
    waterfall.set_live_tuning(true);

    audio::output::start();
    apply_preset(preset_idx_);
}

GhostSpecView::~GhostSpecView() {
    waterfall.stop();
    receiver_model.set_hidden_offset(0);
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void GhostSpecView::on_show() {
    View::on_show();
    shown_ = true;
    waterfall.start();
}

void GhostSpecView::on_hide() {
    shown_ = false;
    waterfall.stop();
    View::on_hide();
}

void GhostSpecView::set_parent_rect(ui::Rect new_parent_rect) {
    View::set_parent_rect(new_parent_rect);
    ui::Rect wf_rect{0, header_height, new_parent_rect.width(), new_parent_rect.height() - header_height};
    waterfall.set_parent_rect(wf_rect);
}

void GhostSpecView::focus() {
    field_preset.focus();
}

void GhostSpecView::step_preset(int32_t delta) {
    int32_t next = static_cast<int32_t>(preset_idx_) + delta;
    if (next < 0) next = static_cast<int32_t>(NUM_PRESETS - 1);
    if (next >= static_cast<int32_t>(NUM_PRESETS)) next = 0;
    apply_preset(static_cast<size_t>(next));
}

void GhostSpecView::apply_preset(size_t idx) {
    if (idx >= NUM_PRESETS) idx = 0;
    preset_idx_ = idx;
    const auto& p = kBandPresets[idx];

    field_preset.set_selected_index(idx, false);
    spec_bw_ = p.spec_bw;
    field_span.set_by_value(static_cast<ui::OptionsField::value_t>(spec_bw_));

    if (field_mod.selected_index_value() != toUType(p.mode)) {
        field_mod.set_by_value(toUType(p.mode));
    } else {
        apply_modulation(p.mode);
    }

    field_frequency.set_value(p.freq_hz);
    receiver_model.set_target_frequency(p.freq_hz);

    const char* mtag = "SPEC";
    if (p.mode == ReceiverModel::Mode::AMAudio) mtag = "AM AUDIO";
    else if (p.mode == ReceiverModel::Mode::NarrowbandFMAudio) mtag = "NFM AUDIO";
    else if (p.mode == ReceiverModel::Mode::WidebandFMAudio) mtag = "WFM AUDIO";

    txt_banner.set(std::string(p.name) + "| " + mtag);
}

void GhostSpecView::apply_spec_span(uint32_t bw_hz) {
    spec_bw_ = bw_hz;
    if (receiver_model.modulation() == ReceiverModel::Mode::SpectrumAnalysis) {
        baseband::set_spectrum(spec_bw_, spec_trigger_);
        receiver_model.set_sampling_rate(spec_bw_);
        receiver_model.set_baseband_bandwidth(spec_bw_ / 2);
    }
}

void GhostSpecView::apply_modulation(ReceiverModel::Mode modulation) {
    waterfall.stop();
    audio::output::mute();
    baseband::shutdown();

    portapack::spi_flash::image_tag_t tag = portapack::spi_flash::image_tag_wideband_spectrum;
    switch (modulation) {
        case ReceiverModel::Mode::AMAudio:
            tag = portapack::spi_flash::image_tag_am_audio;
            break;
        case ReceiverModel::Mode::NarrowbandFMAudio:
            tag = portapack::spi_flash::image_tag_nfm_audio;
            break;
        case ReceiverModel::Mode::WidebandFMAudio:
            tag = portapack::spi_flash::image_tag_wfm_audio;
            break;
        case ReceiverModel::Mode::SpectrumAnalysis:
        default:
            modulation = ReceiverModel::Mode::SpectrumAnalysis;
            tag = portapack::spi_flash::image_tag_wideband_spectrum;
            break;
    }

    baseband::run_image(tag);

    const bool is_spec = (modulation == ReceiverModel::Mode::SpectrumAnalysis);
    if (is_spec) {
        baseband::set_spectrum(spec_bw_, spec_trigger_);
    }

    receiver_model.set_modulation(modulation);
    receiver_model.set_hidden_offset(0);
    receiver_model.set_sampling_rate(is_spec ? spec_bw_ : 3072000);
    receiver_model.set_baseband_bandwidth(is_spec ? (spec_bw_ / 2) : 1750000);

    if (modulation == ReceiverModel::Mode::AMAudio) {
        receiver_model.set_am_configuration(0, AMConfigureMessage::Zoom_waterfall::ZOOM_x_1);
        receiver_model.set_am_squelch_level(field_squelch.value());
        receiver_model.set_frequency_step(5000);
    } else if (modulation == ReceiverModel::Mode::NarrowbandFMAudio) {
        receiver_model.set_nbfm_configuration(0);
        receiver_model.set_squelch_level(field_squelch.value());
        receiver_model.set_frequency_step(5000);
    } else if (modulation == ReceiverModel::Mode::WidebandFMAudio) {
        receiver_model.set_wfm_configuration(0);
        receiver_model.set_frequency_step(100000);
    } else {
        receiver_model.set_frequency_step(250000);
    }

    receiver_model.enable();

    if (modulation == ReceiverModel::Mode::AMAudio ||
        modulation == ReceiverModel::Mode::NarrowbandFMAudio) {
        baseband::set_audio_ddc_frequency(0);
    }

    waterfall.show_audio_spectrum_view(modulation == ReceiverModel::Mode::WidebandFMAudio);
    if (!is_spec) {
        audio::output::unmute();
    }

    if (shown_) {
        waterfall.start();
    }
}

}  // namespace ui::external_app::ghost_spec
