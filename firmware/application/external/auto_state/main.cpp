/*
 * M1DKN1GHT Auto State - Automatic 50-State RF/GPS Detector & Region Auto-Configurator
 * 100% Passive Listen-Only [L] Legal.
 */
#include "ui.hpp"
#include "ui_auto_state.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::auto_state {
void initialize_app(ui::NavigationView& nav) {
    nav.push<AutoStateView>();
}
}  // namespace ui::external_app::auto_state

extern "C" {

__attribute__((section(".external_app.app_auto_state.application_information"), used))
application_information_t _application_information_auto_state = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::auto_state::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "AutoState",
    /*.bitmap_data = */ {
        0x07, 0xE0, 0x18, 0x18, 0x21, 0x84, 0x41, 0x82,
        0x43, 0xC2, 0x87, 0xE1, 0x87, 0xE1, 0x83, 0xC1,
        0x41, 0x82, 0x41, 0x82, 0x20, 0x04, 0x18, 0x18,
        0x07, 0xE0, 0x01, 0x80, 0x01, 0x80, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(0, 224, 128).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 0,

    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
