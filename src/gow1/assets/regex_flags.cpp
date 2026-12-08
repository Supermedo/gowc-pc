// SuperMedo God of War Collection PC - decompiled GOW1: boost::re_detail::verify_options.
#include "gow1/assets/std_error.h"

namespace gowc::assets {

// @gow1 002d0e80 @gow2 001eff40  verify_options(syntax_option_type, match_flag_type): match_extra (0x80000, keep every
// capture) together with match_posix (0x20000) raises logic_error("Usage Error: Can't mix regular
// expression captures with POSIX matching rules"); boost::throw_exception returns in this build, so the
// call just builds and destroys the exception. The syntax options are not looked at.
void regex_verify_options(u32 /*syntax_options*/, u32 match_flags) {
    if ((match_flags & 0x80000) && (match_flags & 0x20000))
        throw_logic_error("Usage Error: Can't mix regular expression captures with POSIX matching rules");
}

}  // namespace gowc::assets
