/*
 * M1DKN1GHT ConvoyTail - On-Device BLE + TPMS Cross-Location Follower & Tail Correlator
 */
#include "ui.hpp"
#include "ui_convoy_watch.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::convoy_watch {
void initialize_app(ui::NavigationView& nav) {
    nav.push<ConvoyWatchView>();
}
}  // namespace ui::external_app::convoy_watch

extern "C" {

__attribute__((section(".external_app.app_convoy_watch.application_information"), used))
application_information_t _application_information_convoy_watch = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::convoy_watch::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "ConvoyTail",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x07, 0xE0, 0x08, 0x10, 0x13, 0xC8,
        0x24, 0x24, 0x28, 0x14, 0x29, 0x94, 0x29, 0x94,
        0x28, 0x14, 0x24, 0x24, 0x13, 0xC8, 0x08, 0x10,
        0x07, 0xE0, 0x01, 0x80, 0x03, 0xC0, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 5,

    // PBTR (~18 KB) >= PTPM (~14 KB) -> zero M4 SRAM overlap when alternating BLE & TPMS
    /*.m4_app_tag = portapack::spi_flash::image_tag_btle_rx */ {'P', 'B', 'T', 'R'},
    /*.m4_app_offset = */ 0x00000000,
};
}
