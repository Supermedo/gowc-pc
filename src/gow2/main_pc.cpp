// SuperMedo God of War Collection PC - GOW2 Windows entry point.
//
// Does what the PS3 C runtime did before main(): set up memory (the arena below 4 GB stands in for the
// PS3's 32-bit address space, the C heap lives in it), run the static initializers in the PS3 order, then
// call main() with the arguments the PS3 passed (argv[0] is the executable's disc path).
#include "gow2/boot/boot.h"
#include "gowc/arena.h"
#include "platform/discord_rpc.h"
#include "platform/game_copy.h"
#include "platform/game_exit.h"
#include "platform/harness/harness.h"
#include "sdk/libc.h"

namespace gowc::boot { int game_main2(int argc, char** argv); }   // boot/main.cpp 0x25c444

#ifndef _WIN32
extern "C" void gowc_run_main_on_arena_stack(int (*fn)(int, char**), int argc, char** argv, int* out_rc);
#endif

int main(int, char**) {
    gowc::arena::init();
    gowc::harness::register_game_commands();
    gowc::harness::start(2);   // PC harness: TCP control server when GOWC_HARNESS is set
    if (!gowc::game_copy::ensure()) return 0;   // the player's game copy (platform/game_copy.h); none: quit
    gowc::platform::game_exit::install();   // (PC feature, issue #74) PC Settings' Exit rows
    gowc::sdk::libc_init();
    gowc::boot::run_static_initializers();
    static char arg0[] = "/dev_bdvd/PS3_GAME/USRDIR/GOW2.self";
    static char* argv[] = {arg0, nullptr};
    gowc::platform::discord_rpc::start(2);
#ifdef _WIN32
    const int rc = gowc::boot::game_main2(1, argv);
#else
    int rc = 0;
    gowc_run_main_on_arena_stack(gowc::boot::game_main2, 1, argv, &rc);
#endif
    gowc::platform::discord_rpc::stop();
    return rc;
}
