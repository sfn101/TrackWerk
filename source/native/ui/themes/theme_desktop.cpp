// DESKTOP (specs/themes.md). Not written yet: it draws as LINE. To write it, give Desktop Theme its own
// overrides (any ThemeParts call, see ui/theme_dx.h) and its own side; edit nothing but this file.

#include "ui/themes/theme_line.h"

namespace pt::ui {

namespace {
class DesktopTheme : public LineTheme {
public:
    const char* name() const override { return "DESKTOP"; }
    bool default_side_left() const override { return true; }
};
}  // namespace

const ThemeParts& theme_desktop() { static const DesktopTheme t; return t; }

}  // namespace pt::ui
