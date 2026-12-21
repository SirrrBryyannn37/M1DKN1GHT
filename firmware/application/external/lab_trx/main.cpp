/*
 * M1DKN1GHT Lab TRX - All-in-One ISM Bench RX/TX Loopback & Antenna/Link Tester
 * Strict [SAFE] + BandGuard interlocked TX for shielded/ISM/own-equipment lab testing.
 */
#include "ui.hpp"
#include "ui_lab_trx.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::lab_trx {
void initialize_app(ui::NavigationView& nav) {
    nav.push<LabTrxView>();
}
}  // namespace ui::external_app::lab_trx

extern "C" {

__attribute__((section(".external_app.app_lab_trx.application_information"), used))
application_information_t _application_information_lab_trx = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::lab_trx::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "BenchTRX",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x18, 0x18, 0x3C, 0x3C, 0x66, 0x66,
        0x42, 0x42, 0x18, 0x18, 0x7E, 0x7E, 0xFF, 0xFF,
        0xFF, 0xFF, 0x7E, 0x7E, 0x18, 0x18, 0x42, 0x42,
        0x66, 0x66, 0x3C, 0x3C, 0x18, 0x18, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 68, 52).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 2,

    // PAMA (20 KB) >= PNFM (19 KB) >= PSGG (~9 KB) >= POOK (8 KB) — zero M4 code overlap
    /*.m4_app_tag = portapack::spi_flash::image_tag_am_audio */ {'P', 'A', 'M', 'A'},
    /*.m4_app_offset = */ 0x00000000,
};
}
