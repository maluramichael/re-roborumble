// re-roborumble-launcher [-data <game folder>] [-ini <file>] [-set <id>=<value>]... [-save] [-play] [-tab <page>]
//                        [-shot <png>] [-quit] [-background] [-size WxH] [-scale N]
// The launcher of anvil ("Big Box", docs/launcher.md there) with the controls of roborumble_launcher.h. Play writes
// what was changed to roborumble.ini beside the program (in the user folder if that cannot be written) and starts
// roborumble; the game folder is remembered in launcher.ini.
#ifdef _WIN32
#include <windows.h>

#include <cstdlib>
#endif

#include "roborumble_launcher.h"

#ifdef _WIN32
#pragma comment(linker,                                                                        \
                "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' " \
                "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

namespace {

int launcher_main(int argc, char** argv) {
    re::launcher::ui::BoxView view(rr::launcher::theme());
    rr::launcher::Launcher launcher(view);
    return re::launcher::ui::run(launcher, view, argc, argv);
}

}  // namespace

#ifdef _WIN32
// A window program: no console opens beside the launcher.
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return launcher_main(__argc, __argv);
}
#else
int main(int argc, char** argv) {
    return launcher_main(argc, argv);
}
#endif
