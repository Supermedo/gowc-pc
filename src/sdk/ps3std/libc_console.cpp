// SuperMedo God of War Collection PC - sys_console / SPU-printf glue (0x3265c4+).
// spu_printf_initialize is already @lib'd in sdk/spurs.cpp; these helpers are the
// console device ops it would install. Host has no LV2 console - succeed as no-ops.
#include "gowc/types.h"

namespace gowc::ps3std {

constexpr s32 k_cell_ok = 0;

// sys_console_write (LV2 0xc0).
// @gow1 003265c4 @gow2 0037537c
s32 console_write(u32 /*len_or_chan*/) { return k_cell_ok; }

// sys_console_read (LV2 0xbf).
// @gow1 00326698 @gow2 00375450
s32 console_read(u32 /*len_or_chan*/) { return k_cell_ok; }

// sys_console_getc (LV2 0xfc).
// @gow1 00326770 @gow2 00375528
s32 console_getc(u32 /*chan*/) { return k_cell_ok; }

// sys_console_putc (LV2 0xfb).
// @gow1 00326840 @gow2 003755f8
s32 console_putc(u32 /*chan*/) { return k_cell_ok; }

// Tear down console device / unmap TTY.
// @gow1 00326918 @gow2 003756d0
s32 console_close() { return k_cell_ok; }

// tty_write probe used while attaching the console (returns channel count).
// @gow1 00326a30 @gow2 003757e8
s32 console_tty_probe() { return 2; }

// Console reader thread body (sys_ppu_thread). Never started on the host.
// @gow1 00326a78 @gow2 00375830
void console_thread_main() {}

// Create the console lwmutex; PS3 stores the create status for the ready check.
// @gow1 00326b8c @gow2 00375944
s32 console_mutex_create() { return k_cell_ok; }

}  // namespace gowc::ps3std

extern "C" {
gowc::s32 fn_003265c4(gowc::u32 a) { return gowc::ps3std::console_write(a); }
gowc::s32 fn_00326698(gowc::u32 a) { return gowc::ps3std::console_read(a); }
gowc::s32 fn_00326770(gowc::u32 a) { return gowc::ps3std::console_getc(a); }
gowc::s32 fn_00326840(gowc::u32 a) { return gowc::ps3std::console_putc(a); }
gowc::s32 fn_00326918() { return gowc::ps3std::console_close(); }
gowc::s32 fn_00326a30() { return gowc::ps3std::console_tty_probe(); }
void fn_00326a78() { gowc::ps3std::console_thread_main(); }
gowc::s32 fn_00326b8c() { return gowc::ps3std::console_mutex_create(); }
}
