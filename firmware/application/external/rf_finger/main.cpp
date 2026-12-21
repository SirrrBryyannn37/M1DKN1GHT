/*
 * M1DKN1GHT SigFinger RTX - Live 256-Bin FFT Signal Fingerprinter + Matched Bench Carrier/Tone RTX
 */
#include "ui.hpp"
#include "ui_rf_finger.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::rf_finger {
void initialize_app(ui::NavigationView& nav) {
    nav.push<RfFingerView>();
}
}  // namespace ui::external_app::rf_finger

extern "C" {

__attribute__((section(".external_app.app_rf_finger.application_information"), used))
application_information_t _application_information_rf_finger = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::rf_finger::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "SigFinger",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x07, 0xE0, 0x18, 0x18, 0x27, 0xE4,
        0x48, 0x12, 0x53, 0xCA, 0x54, 0x2A, 0x55, 0xAA,
        0x54, 0x2A, 0x53, 0xCA, 0x48, 0x12, 0x27, 0xE4,
        0x18, 0x18, 0x07, 0xE0, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 3,

    // PCAP (~12 KB) >= PSGG (~9 KB) -> zero M4 SRAM overlap
    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
