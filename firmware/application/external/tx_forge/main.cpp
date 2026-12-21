/*
 * M1DKN1GHT TX Forge - Multi-Waveform Programmable Lab Transmitter & Live RX Monitor RTX
 * Strict [SAFE] default + /SETTINGS/TX_ARM.FLAG + BandGuard hard-block on protected bands.
 */
#include "ui.hpp"
#include "ui_tx_forge.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::tx_forge {
void initialize_app(ui::NavigationView& nav) {
    nav.push<TxForgeView>();
}
}  // namespace ui::external_app::tx_forge

extern "C" {

__attribute__((section(".external_app.app_tx_forge.application_information"), used))
application_information_t _application_information_tx_forge = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::tx_forge::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "TX Forge",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x03, 0xC0, 0x0F, 0xF0, 0x1C, 0x38,
        0x30, 0x0C, 0x23, 0xC4, 0x47, 0xE2, 0x4C, 0x32,
        0x47, 0xE2, 0x23, 0xC4, 0x30, 0x0C, 0x1C, 0x38,
        0x0F, 0xF0, 0x03, 0xC0, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 58, 68).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 1,

    // PCAP (~12 KB) >= PSGG (~9 KB) >= POOK (~8 KB) -> zero M4 SRAM overlap
    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
