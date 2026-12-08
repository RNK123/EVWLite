#pragma once

#include "ui/ThemeChromeQss.h"
#include "ui/ThemeWidgetsQss.h"

namespace evw {

// "Sport dynamique" theme — East (#1E6BFF) vs West (#E8112D), gold for champions/winners.
inline QString darkThemeQss() {
    return themeChromeQss() + themeWidgetsQss();
}

} // namespace evw
