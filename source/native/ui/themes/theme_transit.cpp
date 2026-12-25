// TRANSIT (specs/themes.md). Not written yet: it draws as LINE. To write it, give Transit Theme its own
// overrides (any ThemeParts call, see ui/theme_dx.h) and its own side; edit nothing but this file.

#include "ui/themes/theme_line.h"

namespace pt::ui {

namespace {
class TransitTheme : public LineTheme {
public:
    const char* name() const override { return "TRANSIT"; }
    bool default_side_left() const override { return false; }
};
}  // namespace

const ThemeParts& theme_transit() { static const TransitTheme t; return t; }

}  // namespace pt::ui
