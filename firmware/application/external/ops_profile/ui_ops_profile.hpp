#ifndef __UI_OPS_PROFILE_HPP__
#define __UI_OPS_PROFILE_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"

#include <string>

namespace ui::external_app::ops_profile {

class OpsProfileView : public ui::View {
   public:
    explicit OpsProfileView(ui::NavigationView& nav);
    void focus() override;
    std::string title() const override { return "M1DKN1GHT Deck"; }

   private:
    ui::NavigationView& nav_;

    void set_stealth();
    void set_field();
    void set_tscm();
    void set_high_sens();

    ui::Text txt_hdr{{4, 8, 232, 16}, "M1DKN1GHT TACTICAL DECK"};
    ui::Text txt_stat{{4, 30, 232, 16}, "Pick 1-tap RF/OPSEC mode:"};

    ui::Button btn_stealth{{8, 56, 224, 36}, "STEALTH (MUTE + DIM + SAFE)"};
    ui::Button btn_field{{8, 98, 224, 36}, "FIELD SCAN (LNA32 VGA32)"};
    ui::Button btn_tscm{{8, 140, 224, 36}, "TSCM SWEEP (CLEAN GAIN)"};
    ui::Button btn_dx{{8, 182, 224, 36}, "WEAK-SIG DX (AMP+LNA40)"};

    ui::Text txt_tip{{4, 228, 232, 16}, "M1DKN1GHT: 32 Custom RF Apps"};
    ui::Button btn_done{{48, 254, 144, 34}, "DONE / HOME MENU"};
};

}  // namespace ui::external_app::ops_profile

#endif
