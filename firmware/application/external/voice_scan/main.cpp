/*
 * M1DKN1GHT Voice Scan - 1-Tap Plain-English Live Audio Scanner
 * Categories: Retail/Security (MURS + Dot), Walkies (FRS/GMRS), NOAA Weather,
 * Marine VHF, Airport ATC (AM), and Ham Simplex. 100% Passive RX Only.
 */
#include "ui.hpp"
#include "ui_voice_scan.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::voice_scan {
void initialize_app(ui::NavigationView& nav) {
    nav.push<VoiceScanView>();
}
}  // namespace ui::external_app::voice_scan

extern "C" {

__attribute__((section(".external_app.app_voice_scan.application_information"), used))
application_information_t _application_information_voice_scan = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::voice_scan::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "VoiceScan",
    /*.bitmap_data = */ {
        0x03, 0xC0, 0x07, 0xE0, 0x06, 0x60, 0x06, 0x60,
        0x06, 0x60, 0x07, 0xE0, 0x13, 0xC8, 0x10, 0x08,
        0x08, 0x10, 0x07, 0xE0, 0x01, 0x80, 0x01, 0x80,
        0x07, 0xE0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(0, 224, 128).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 2,

    /*.m4_app_tag = portapack::spi_flash::image_tag_am_audio */ {'P', 'A', 'M', 'A'},
    /*.m4_app_offset = */ 0x00000000,
};
}
