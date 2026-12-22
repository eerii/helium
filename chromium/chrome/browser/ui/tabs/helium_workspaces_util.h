// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_TABS_HELIUM_WORKSPACES_UTIL_H_
#define CHROME_BROWSER_UI_TABS_HELIUM_WORKSPACES_UTIL_H_

#include <string>
#include <vector>

#include "components/tabs/public/tab_interface.h"
#include "third_party/skia/include/core/SkColor.h"

namespace tabs {
class TabInterface;
}  // namespace tabs

class BrowserWindowInterface;
class TabStripModel;

namespace helium_pins {
class PinList;
struct Pin;
}  // namespace helium_pins

namespace helium_workspaces {

// Returns the display color for a workspace palette key.
SkColor GetWorkspaceColor(const std::string& color_key);

// Returns the localized color name for a workspace palette key.
std::u16string GetWorkspaceColorName(const std::string& color_key);

// Returns the workspace palette keys in display order.
const std::vector<std::string>& GetColorPalette();

// Session extra data key shared by windows (active workspace) and tabs (tab
// workspace). Window and tab extra data are stored in separate namespaces.
inline constexpr char kWorkspaceSessionKey[] = "helium.workspace_id";

// Returns the active workspace of the window, or the profile default if none
// is set.
std::string GetActiveWorkspaceId(BrowserWindowInterface* browser);

// Returns the workspace of the tab, falling back to the profile default.
std::string GetWorkspaceId(tabs::TabInterface* tab);

// Returns the tabs of workspace_id in model order. Pinned tabs of other
// workspaces are left out, and when include_pins is false all pins are.
std::vector<tabs::TabInterface*> GetTabsForWorkspace(
    TabStripModel* model,
    const std::string& workspace_id,
    bool include_pins = true);

// Switches browser to workspace_id, activating the most recently active tab of
// that workspace or opening a new tab there when it has none. Returns whether
// the workspace exists.
bool SwitchWorkspace(BrowserWindowInterface* browser,
                     const std::string& workspace_id);

}  // namespace helium_workspaces

#endif  // CHROME_BROWSER_UI_TABS_HELIUM_WORKSPACES_UTIL_H_
