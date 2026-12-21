/*
 * ARMED-GHOST-v9 PulseForge - Interactive Sub-GHz Waveform Forge & OOK/SUB TX
 */

#include "ui.hpp"
#include "ui_pulse_forge.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::pulse_forge {
void initialize_app(ui::NavigationView& nav) {
    nav.push<PulseForgeView>();
}
}  // namespace ui::external_app::pulse_forge

extern "C" {

__attribute__((section(".external_app.app_pulse_forge.application_information"), used))
application_information_t _application_information_pulse_forge = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::pulse_forge::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "PulseForge",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x7F, 0xFE, 0x80, 0x01, 0x9C, 0x71,
        0x94, 0x51, 0x94, 0x51, 0xB7, 0x5D, 0x80, 0x01,
        0x80, 0x01, 0x81, 0x81, 0x83, 0xC1, 0x87, 0xE1,
        0x81, 0x81, 0x80, 0x01, 0x7F, 0xFE, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color::orange().v,
    /*.menu_location = */ app_location_t::TX,
    /*.desired_menu_position = */ 0,

    /*.m4_app_tag = portapack::spi_flash::image_tag_ook */ {'P', 'O', 'O', 'K'},
    /*.m4_app_offset = */ 0x00000000,
};
}
