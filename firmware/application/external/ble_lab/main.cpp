/*
 * M1DKN1GHT BLE Lab - Interactive BLE Advertising RX + 5-Profile Lab Beacon / Clone-Self TXRX
 * Built to test your own BLE scanners, CatSniffer, nRF52840, Wireshark & LilyGO in your lab.
 */
#include "ui.hpp"
#include "ui_ble_lab.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::ble_lab {
void initialize_app(ui::NavigationView& nav) {
    nav.push<BleLabView>();
}
}  // namespace ui::external_app::ble_lab

extern "C" {

__attribute__((section(".external_app.app_ble_lab.application_information"), used))
application_information_t _application_information_ble_lab = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::ble_lab::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "BLE Lab",
    /*.bitmap_data = */ {
        0x01, 0x80, 0x01, 0xC0, 0x09, 0xE0, 0x0D, 0xB0,
        0x07, 0xB0, 0x03, 0xE0, 0x01, 0xC0, 0x03, 0xE0,
        0x07, 0xB0, 0x0D, 0xB0, 0x09, 0xE0, 0x01, 0xC0,
        0x01, 0x80, 0x00, 0x00, 0x7E, 0x7E, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 68, 52).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 3,

    // PBTR (15 KB) > PBTT (10 KB) — zero M4 code overlap when switching RX <-> TX
    /*.m4_app_tag = portapack::spi_flash::image_tag_btle_rx */ {'P', 'B', 'T', 'R'},
    /*.m4_app_offset = */ 0x00000000,
};
}
