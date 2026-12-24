// FIELD (specs/themes.md). Not written yet: it draws as LINE. To write it, give Field Theme its own
// overrides (any ThemeParts call, see ui/theme_dx.h) and its own side; edit nothing but this file.

#include "ui/themes/theme_line.h"

namespace pt::ui {

namespace {
class FieldTheme : public LineTheme {
public:
    const char* name() const override { return "FIELD"; }
    bool default_side_left() const override { return true; }
};
}  // namespace

const ThemeParts& theme_field() { static const FieldTheme t; return t; }

}  // namespace pt::ui
