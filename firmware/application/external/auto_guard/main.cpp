/*
 * M1DKN1GHT AutoGuard & Keyfob RTX - RollJam Jammer Alarm + Keyfob Copy -> Vault -> TX Replay
 */
#include "ui.hpp"
#include "ui_auto_guard.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::auto_guard {
void initialize_app(ui::NavigationView& nav) {
    nav.push<AutoGuardView>();
}
}  // namespace ui::external_app::auto_guard

extern "C" {

__attribute__((section(".external_app.app_auto_guard.application_information"), used))
application_information_t _application_information_auto_guard = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::auto_guard::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "KeyfobRTX",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x03, 0xC0, 0x0F, 0xF0, 0x18, 0x18,
        0x3F, 0xFC, 0x7F, 0xFE, 0x6D, 0xB6, 0x7F, 0xFE,
        0x7F, 0xFE, 0x3C, 0x3C, 0x18, 0x18, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 2,

    // PREP (21,124 B) >= PCAP (19,680 B) -> zero M4/M0 SRAM overlap
    /*.m4_app_tag = portapack::spi_flash::image_tag_replay */ {'P', 'R', 'E', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
