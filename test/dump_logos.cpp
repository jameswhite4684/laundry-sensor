// dump_logos.cpp - Print the logo macros exactly as the compiler expands them.
//
// WHY THIS EXISTS RATHER THAN A REGEX
// ----------------------------------
// check_page_sizes.py originally pulled these marks out of logo.h by matching
// string literals. That silently produced the WRONG ANSWER: LOGO_ARCS appears in
// LOGO_WASHER_SVG as a bare macro token, not inside quotes, so a literal-matching
// regex discarded it. The script cheerfully measured a droplet with no signal
// arcs, reported 301 bytes, and passed.
//
// Which is the exact failure the script exists to prevent -- a size check that
// measures something other than what ships. So the real preprocessor does it
// instead, and the script parses this program's output.
//
// Build:  g++ -std=c++17 -I ../src dump_logos.cpp -o dump_logos

#include <cstdio>

#include "web/logo.h"

int main() {
  // One name=value pair per line. The values contain no newlines, so the script
  // can split on the first '=' and take the rest verbatim.
  printf("LOGO_INLINE_BUDGET=%d\n", LOGO_INLINE_BUDGET);
  printf("BRAND_CSS=%s\n", BRAND_CSS);
  printf("BRAND_HEADER=%s\n", BRAND_HEADER);
  printf("BRAND_FOOTER=%s\n", BRAND_FOOTER);
  printf("LOGO_WASHER_SVG=%s\n", LOGO_WASHER_SVG);
  printf("LOGO_DRYER_SVG=%s\n", LOGO_DRYER_SVG);
  printf("LOGO_FAVICON_WASHER=%s\n", LOGO_FAVICON_WASHER);
  printf("LOGO_FAVICON_DRYER=%s\n", LOGO_FAVICON_DRYER);
  return 0;
}
