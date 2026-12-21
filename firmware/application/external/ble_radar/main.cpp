/*
 * ARMED-GHOST-v9 BleRadar - 2D BLE/AirTag Proximity Radar & Lab Beacon TX
 */

#include "ui.hpp"
#include "ui_ble_radar.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::ble_radar {
void initialize_app(ui::NavigationView& nav) {
    nav.push<BleRadarView>();
}
}  // namespace ui::external_app::ble_radar

extern "C" {

__attribute__((section(".external_app.app_ble_radar.application_information"), used))
application_information_t _application_information_ble_radar = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::ble_radar::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "BleRadar",
    /*.bitmap_data = */ {
        0x07, 0xE0, 0x18, 0x18, 0x21, 0x84, 0x41, 0xC2,
        0x49, 0xA2, 0x85, 0x91, 0x83, 0xA1, 0x81, 0xC1,
        0x81, 0xC1, 0x83, 0xA1, 0x85, 0x91, 0x49, 0xA2,
        0x41, 0xC2, 0x21, 0x84, 0x18, 0x18, 0x07, 0xE0
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 2,

    /*.m4_app_tag = portapack::spi_flash::image_tag_btle_rx */ {'P', 'B', 'T', 'R'},
    /*.m4_app_offset = */ 0x00000000,
};
}
