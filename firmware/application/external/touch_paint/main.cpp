/*
 * ARMED-GHOST-v9 TouchPaint - Interactive Touchscreen RF Waterfall Art Studio
 */

#include "ui.hpp"
#include "ui_touch_paint.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::touch_paint {
void initialize_app(ui::NavigationView& nav) {
    nav.push<TouchPaintView>();
}
}  // namespace ui::external_app::touch_paint

extern "C" {

__attribute__((section(".external_app.app_touch_paint.application_information"), used))
application_information_t _application_information_touch_paint = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::touch_paint::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "TouchPaint",
    /*.bitmap_data = */ {
        0x00, 0x1E, 0x00, 0x3F, 0x00, 0x7F, 0x00, 0xFE,
        0x01, 0xFC, 0x03, 0xF8, 0x07, 0xF0, 0x0F, 0xE0,
        0x1F, 0xC0, 0x3F, 0x80, 0x7F, 0x00, 0x7E, 0x00,
        0xFC, 0x00, 0xF8, 0x00, 0xF0, 0x00, 0xE0, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::TX,
    /*.desired_menu_position = */ 1,

    /*.m4_app_tag = portapack::spi_flash::image_tag_spectrum_painter */ {'P', 'S', 'P', 'T'},
    /*.m4_app_offset = */ 0x00000000,
};
}
