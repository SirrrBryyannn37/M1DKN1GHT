/*
 * M1DKN1GHT IoT Matrix RTX - Zigbee 16-Ch + Z-Wave + LoRa/Meshtastic + Smart-Home OOK 2-Way RTX
 */
#include "ui.hpp"
#include "ui_smart_audit.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::smart_audit {
void initialize_app(ui::NavigationView& nav) {
    nav.push<SmartAuditView>();
}
}  // namespace ui::external_app::smart_audit

extern "C" {

__attribute__((section(".external_app.app_smart_audit.application_information"), used))
application_information_t _application_information_smart_audit = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::smart_audit::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "IoT Matrix",
    /*.bitmap_data = */ {
        0x01, 0x80, 0x03, 0xC0, 0x0E, 0x70, 0x38, 0x1C,
        0x61, 0x86, 0x43, 0xC2, 0x46, 0x62, 0x4C, 0x32,
        0x46, 0x62, 0x43, 0xC2, 0x61, 0x86, 0x38, 0x1C,
        0x0E, 0x70, 0x03, 0xC0, 0x01, 0x80, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(28, 136, 255).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 4,

    // PCAP (~12 KB) >= POOK (~8 KB) -> zero M4 SRAM overlap
    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
