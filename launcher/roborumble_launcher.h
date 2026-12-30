// What re-roborumble-launcher adds to the launcher of anvil (re::launcher): the settings of roborumble.ini, the
// switches of roborumble.exe, the game folder and the box. One control per setting and per switch,
// tests/test_launcher.cpp holds this. -background is the exception: a control for it would start a game nobody can see.
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "re/launcher/box_view.h"

namespace rr::launcher {

re::launcher::Info info();
// The title picture, the lettering, the spine and the colours of the design. `main` follows the side that is chosen.
re::launcher::ui::Theme theme();

class Launcher : public re::launcher::Launcher {
public:
    explicit Launcher(re::launcher::ui::BoxView& view);
    std::string opened;  // what the last button opened; an unattended run opens nothing and only notes it

protected:
    void declare() override;
    std::string ini_path(const re::launcher::IniSpec& spec) const override;
    void loaded() override;
    void changed(const std::string& id) override;
    std::vector<std::string> folder_candidates() override;
    re::launcher::FolderState check_folder(const std::string& folder) override;
    std::optional<std::string> read_value(const re::launcher::Control& control, const re::launcher::IniFile& ini,
                                          const re::launcher::IniRef& ref) override;
    bool write_value(const re::launcher::Control& control, re::launcher::IniFile& ini,
                     const std::string& ini_id) override;
    std::vector<std::string> arguments() override;
    void pressed(const std::string& id, re::launcher::Progress& progress) override;

private:
    const std::string& files() const;  // settings, saves and log
    mutable std::string files_;
    bool numbered_menu_key_ = false;  // menu_key of roborumble.ini is still a number, as older versions wrote it
    void restyle();                   // the colour and the line on the piece follow the settings
    re::launcher::ui::BoxView& box_;
};

}  // namespace rr::launcher
