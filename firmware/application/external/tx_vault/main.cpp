/*
 * M1DKN1GHT All-RF Arsenal Hub - 1-Tap Master Launcher for ALL 135 RX, TX & RTX Tools
 */
#include "ui.hpp"
#include "ui_tx_vault.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::tx_vault {
void initialize_app(ui::NavigationView& nav) {
    nav.push<TxVaultView>();
}
}  // namespace ui::external_app::tx_vault

extern "C" {

__attribute__((section(".external_app.app_tx_vault.application_information"), used))
application_information_t _application_information_tx_vault = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::tx_vault::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "All Tools",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x3C, 0x3C, 0x66, 0x66, 0xC3, 0xC3,
        0x99, 0x99, 0xBD, 0xBD, 0xFF, 0xFF, 0x7E, 0x7E,
        0x7E, 0x7E, 0xFF, 0xFF, 0xBD, 0xBD, 0x99, 0x99,
        0xC3, 0xC3, 0x66, 0x66, 0x3C, 0x3C, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 68, 52).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 0,

    // Pure launcher UI (no baseband loaded) -> full 32 KB SRAM
    /*.m4_app_tag = */ {0, 0, 0, 0},
    /*.m4_app_offset = */ 0x00000000,
};
}
