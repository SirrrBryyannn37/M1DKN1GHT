/*
 * M1DKN1GHT WiFi Ops - 38-Ch 2.4/5G Thermal Waterfall, Hidden Cam/AP Compass & Jammer Event Log
 */
#include "ui.hpp"
#include "ui_wifi_audit.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::wifi_audit {
void initialize_app(ui::NavigationView& nav) {
    nav.push<WifiAuditView>();
}
}  // namespace ui::external_app::wifi_audit

extern "C" {

__attribute__((section(".external_app.app_wifi_audit.application_information"), used))
application_information_t _application_information_wifi_audit = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::wifi_audit::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "WiFi Ops",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x07, 0xE0, 0x3F, 0xFC, 0x70, 0x0E,
        0xC7, 0xE3, 0x1F, 0xF8, 0x38, 0x1C, 0x07, 0xE0,
        0x0F, 0xF0, 0x0C, 0x30, 0x01, 0x80, 0x03, 0xC0,
        0x03, 0xC0, 0x01, 0x80, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 8,

    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
