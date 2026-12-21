/*
 * ARMED-GHOST-v9 OpsecGuard - 6-Band RF TSCM & BLE Tail-Guard Shield
 */
#include "ui.hpp"
#include "ui_opsec_guard.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::opsec_guard {
void initialize_app(ui::NavigationView& nav) {
    nav.push<OpsecGuardView>();
}
}  // namespace ui::external_app::opsec_guard

extern "C" {

__attribute__((section(".external_app.app_opsec_guard.application_information"), used))
application_information_t _application_information_opsec_guard = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::opsec_guard::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "OpsecGuard",
    /*.bitmap_data = */ {
        0x07, 0xE0, 0x1F, 0xF8, 0x38, 0x1C, 0x61, 0x86,
        0x63, 0xC6, 0x67, 0xE6, 0x67, 0xE6, 0x63, 0xC6,
        0x31, 0x8C, 0x38, 0x1C, 0x1C, 0x38, 0x0E, 0x70,
        0x07, 0xE0, 0x03, 0xC0, 0x01, 0x80, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 132, 0).v,
    /*.menu_location = */ app_location_t::UTILITIES,
    /*.desired_menu_position = */ 2,

    /*.m4_app_tag = portapack::spi_flash::image_tag_btle_rx */ {'P', 'B', 'T', 'R'},  // PBTR > PCAP so switching to BLE never overwrites app code
    /*.m4_app_offset = */ 0x00000000,
};
}
