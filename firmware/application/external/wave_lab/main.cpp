/*
 * ARMED-GHOST-v8 WaveLab - Live Sub-GHz Digital Oscilloscope & Pulse Decoder
 */

#include "ui.hpp"
#include "ui_wave_lab.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::wave_lab {
void initialize_app(ui::NavigationView& nav) {
    nav.push<WaveLabView>();
}
}  // namespace ui::external_app::wave_lab

extern "C" {

__attribute__((section(".external_app.app_wave_lab.application_information"), used))
application_information_t _application_information_wave_lab = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::wave_lab::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "WaveLab",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x7F, 0xFE, 0x80, 0x01, 0x80, 0x01,
        0x8E, 0x39, 0x8A, 0x29, 0x8A, 0x29, 0x8A, 0x29,
        0xBA, 0x2F, 0x80, 0x01, 0x88, 0x89, 0x94, 0x51,
        0x80, 0x01, 0x80, 0x01, 0x7F, 0xFE, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color::yellow().v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 3,

    /*.m4_app_tag = portapack::spi_flash::image_tag_protoview */ {'P', 'P', 'V', 'W'},
    /*.m4_app_offset = */ 0x00000000,
};
}
