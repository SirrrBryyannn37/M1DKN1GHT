/*
 * M1DKN1GHT RF Geiger - Physical Hot/Cold AirTag, Bug & Transmitter Locator (100% Passive RX)
 */
#include "ui.hpp"
#include "ui_rf_geiger.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::rf_geiger {
void initialize_app(ui::NavigationView& nav) {
    nav.push<RfGeigerView>();
}
}  // namespace ui::external_app::rf_geiger

extern "C" {

__attribute__((section(".external_app.app_rf_geiger.application_information"), used))
application_information_t _application_information_rf_geiger = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::rf_geiger::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "RF Geiger",
    /*.bitmap_data = */ {
        0x03, 0xC0, 0x0C, 0x30, 0x10, 0x08, 0x23, 0xC4,
        0x44, 0x22, 0x49, 0x92, 0x52, 0x4A, 0x55, 0xAA,
        0x52, 0x4A, 0x49, 0x92, 0x44, 0x22, 0x23, 0xC4,
        0x10, 0x08, 0x0C, 0x30, 0x03, 0xC0, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(0, 224, 128).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 2,

    // PBTR >= PCAP -> zero M4/M0 SRAM overlap when toggling BLE Lock vs RF Carrier Hunt
    /*.m4_app_tag = portapack::spi_flash::image_tag_btle_rx */ {'P', 'B', 'T', 'R'},
    /*.m4_app_offset = */ 0x00000000,
};
}
