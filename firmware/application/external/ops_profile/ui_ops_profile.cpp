#include "ui_ops_profile.hpp"
#include "audio.hpp"
#include "portapack.hpp"
#include "portapack_persistent_memory.hpp"
#include "radio.hpp"
#include "receiver_model.hpp"

using namespace portapack;

namespace ui::external_app::ops_profile {

OpsProfileView::OpsProfileView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&txt_hdr, &txt_stat, &btn_stealth, &btn_field, &btn_tscm, &btn_dx, &txt_tip, &btn_done});

    txt_hdr.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_stat.set_style(ui::Theme::getInstance()->fg_green);
    txt_tip.set_style(ui::Theme::getInstance()->fg_yellow);

    btn_stealth.on_select = [this](ui::Button&) { set_stealth(); };
    btn_field.on_select   = [this](ui::Button&) { set_field(); };
    btn_tscm.on_select    = [this](ui::Button&) { set_tscm(); };
    btn_dx.on_select      = [this](ui::Button&) { set_high_sens(); };
    btn_done.on_select    = [this](ui::Button&) { nav_.pop(); };
}

void OpsProfileView::focus() { btn_stealth.focus(); }

void OpsProfileView::set_stealth() {
    radio::tx_disarm();
    persistent_memory::set_config_speaker_disable(true);
    persistent_memory::set_config_audio_mute(true);
    audio::output::update_audio_mute();
    persistent_memory::set_stealth_mode(true);
    receiver_model.set_rf_amp(false);
    receiver_model.set_lna(24);
    receiver_model.set_vga(20);
    txt_stat.set("MODE: STEALTH (MUTE + SAFE)");
    txt_stat.set_style(ui::Theme::getInstance()->fg_green);
}

void OpsProfileView::set_field() {
    persistent_memory::set_stealth_mode(false);
    persistent_memory::set_config_speaker_disable(false);
    persistent_memory::set_config_audio_mute(false);
    audio::output::update_audio_mute();
    receiver_model.set_rf_amp(false);
    receiver_model.set_lna(32);
    receiver_model.set_vga(32);
    txt_stat.set("MODE: FIELD SCAN (LNA32/32)");
    txt_stat.set_style(ui::Theme::getInstance()->fg_cyan);
}

void OpsProfileView::set_tscm() {
    persistent_memory::set_stealth_mode(true);
    persistent_memory::set_config_speaker_disable(true);
    persistent_memory::set_config_audio_mute(true);
    audio::output::update_audio_mute();
    receiver_model.set_rf_amp(false);
    receiver_model.set_lna(32);
    receiver_model.set_vga(24);
    txt_stat.set("MODE: TSCM SWEEP READY!");
    txt_stat.set_style(ui::Theme::getInstance()->fg_yellow);
}

void OpsProfileView::set_high_sens() {
    persistent_memory::set_stealth_mode(false);
    persistent_memory::set_config_speaker_disable(false);
    persistent_memory::set_config_audio_mute(false);
    audio::output::update_audio_mute();
    receiver_model.set_rf_amp(true);
    receiver_model.set_lna(40);
    receiver_model.set_vga(32);
    txt_stat.set("MODE: DX HIGH-GAIN (AMP ON)");
    txt_stat.set_style(ui::Theme::getInstance()->fg_red);
}

}  // namespace ui::external_app::ops_profile
