// ctest: PRES-01 config pre-skip mapping (card E3.1).
// Proves the DisplaySettings.xml <FullScreen> -> pre-skip decision mapping without a
// game session: fullScreen==1 && valid => pre-skip; 0/2/-1/invalid => no pre-skip.
// Mirrors eliteExclusivePreferred() in src/dxgi_observer.cpp against the real parser
// (Config::parseEliteDisplaySettingsXml).

#include "config.h"

#include <cstdio>
#include <string>

namespace {

int g_failures = 0;

void expect(bool cond, const char* what) {
    if (!cond) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    } else {
        std::printf("ok:   %s\n", what);
    }
}

// Same predicate as eliteExclusivePreferred() in dxgi_observer.cpp.
bool preSkipFor(const edpe::Config::EliteDisplaySettings& disp) {
    return disp.valid && disp.fullScreen == 1;
}

edpe::Config::EliteDisplaySettings parseWith(int mode) {
    std::string xml = "<Root><ScreenWidth>2560</ScreenWidth><ScreenHeight>1440</ScreenHeight>";
    if (mode >= 0) {
        xml += "<FullScreen>" + std::to_string(mode) + "</FullScreen>";
    }
    xml += "</Root>";
    return edpe::Config::parseEliteDisplaySettingsXml(xml);
}

} // namespace

int main() {
    expect(preSkipFor(parseWith(1)), "FullScreen=1 (exclusive) => pre-skip");
    expect(!preSkipFor(parseWith(0)), "FullScreen=0 (windowed) => no pre-skip");
    expect(!preSkipFor(parseWith(2)), "FullScreen=2 (borderless) => no pre-skip");
    expect(!preSkipFor(parseWith(-1)), "missing <FullScreen> tag => no pre-skip");

    // Out-of-range value rejected by parser bounds (0..2): fullScreen stays -1.
    const auto bogus = edpe::Config::parseEliteDisplaySettingsXml(
        "<Root><ScreenWidth>1920</ScreenWidth><ScreenHeight>1080</ScreenHeight>"
        "<FullScreen>7</FullScreen></Root>");
    expect(!preSkipFor(bogus), "FullScreen=7 (out of range) => no pre-skip");

    // Unreadable/garbage content: parser yields invalid => no pre-skip.
    const auto garbage = edpe::Config::parseEliteDisplaySettingsXml("not xml at all");
    expect(!preSkipFor(garbage), "unreadable xml => invalid => no pre-skip");

    // Validity requires screen dimensions too (parser contract): mode=1 with dims is valid.
    expect(parseWith(1).valid, "FullScreen=1 fixture parses as valid settings");

    if (g_failures) {
        std::printf("cfg_display_mode_preskip_test: %d FAILURES\n", g_failures);
        return 1;
    }
    std::printf("cfg_display_mode_preskip_test: all assertions passed\n");
    return 0;
}
