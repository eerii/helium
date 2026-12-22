// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "base/no_destructor.h"
#include "chrome/browser/ui/tabs/helium_workspaces_util.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "chrome/browser/ui/browser_tabstrip.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/helium_workspace_tab_controller.h"
#include "chrome/browser/ui/tabs/helium_workspaces_service.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "components/tabs/public/tab_interface.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/l10n/l10n_util.h"
#include "url/gurl.h"

namespace helium_workspaces {

namespace {

struct WorkspaceColor {
  const char* key;
  SkColor color;
  int string_id;
};

constexpr WorkspaceColor kWorkspaceColors[] = {
    {"blue", SkColorSetRGB(0x3B, 0x82, 0xF6), IDS_WORKSPACE_COLOR_BLUE},
    {"red", SkColorSetRGB(0xE5, 0x53, 0x53), IDS_WORKSPACE_COLOR_RED},
    {"yellow", SkColorSetRGB(0xE0, 0xB0, 0x30), IDS_WORKSPACE_COLOR_YELLOW},
    {"green", SkColorSetRGB(0x3F, 0xB9, 0x50), IDS_WORKSPACE_COLOR_GREEN},
    {"purple", SkColorSetRGB(0x9B, 0x59, 0xD0), IDS_WORKSPACE_COLOR_PURPLE},
    {"pink", SkColorSetRGB(0xE0, 0x5C, 0x9A), IDS_WORKSPACE_COLOR_PINK},
    {"cyan", SkColorSetRGB(0x2A, 0xA9, 0xB8), IDS_WORKSPACE_COLOR_CYAN},
    {"orange", SkColorSetRGB(0xE0, 0x7A, 0x2E), IDS_WORKSPACE_COLOR_ORANGE},
    {"grey", SkColorSetRGB(0x80, 0x86, 0x8B), IDS_WORKSPACE_COLOR_GREY},
};

const WorkspaceColor& FindWorkspaceColor(const std::string& key) {
  for (const WorkspaceColor& entry : kWorkspaceColors) {
    if (key == entry.key) {
      return entry;
    }
  }
  return kWorkspaceColors[0];
}

std::vector<std::string> BuildPalette() {
  std::vector<std::string> palette;
  for (const WorkspaceColor& entry : kWorkspaceColors) {
    palette.emplace_back(entry.key);
  }
  return palette;
}

}  // namespace

const std::vector<std::string>& GetColorPalette() {
  static const base::NoDestructor<std::vector<std::string>> palette(
      BuildPalette());
  return *palette;
}

SkColor GetWorkspaceColor(const std::string& color_key) {
  return FindWorkspaceColor(color_key).color;
}

std::u16string GetWorkspaceColorName(const std::string& color_key) {
  return l10n_util::GetStringUTF16(FindWorkspaceColor(color_key).string_id);
}

std::string GetActiveWorkspaceId(BrowserWindowInterface* browser) {
  if (!browser) {
    return std::string();
  }

  HeliumWorkspacesService* const service =
      HeliumWorkspacesService::GetForProfile(browser->GetProfile());
  return service ? service->GetActiveWorkspaceId(browser) : std::string();
}

std::string GetWorkspaceId(tabs::TabInterface* tab) {
  if (!tab) {
    return std::string();
  }

  BrowserWindowInterface* const browser = tab->GetBrowserWindowInterface();
  HeliumWorkspacesService* const service =
      browser ? HeliumWorkspacesService::GetForProfile(browser->GetProfile())
              : nullptr;

  if (HeliumWorkspaceTabController* const controller =
          HeliumWorkspaceTabController::From(tab);
      controller && !controller->workspace_id().empty()) {
    if (!service || service->HasWorkspace(controller->workspace_id())) {
      return controller->workspace_id();
    }
  }

  if (!service) {
    return std::string();
  }

  const std::string active =
      browser ? service->GetActiveWorkspaceId(browser) : std::string();
  return service->HasWorkspace(active) ? active
                                       : service->GetDefaultWorkspaceId();
}

std::vector<tabs::TabInterface*> GetTabsForWorkspace(
    TabStripModel* model,
    const std::string& workspace_id,
    bool include_pins) {
  std::vector<tabs::TabInterface*> tabs;
  if (!model) {
    return tabs;
  }

  for (int index = 0; index < model->count(); ++index) {
    tabs::TabInterface* const tab = model->GetTabAtIndex(index);
    if (!tab) {
      continue;
    }
    if (tab->IsPinned()) {
      if (include_pins) {
        tabs.push_back(tab);
      }
      continue;
    }
    if (GetWorkspaceId(tab) == workspace_id) {
      tabs.push_back(tab);
    }
  }

  return tabs;
}

bool SwitchWorkspace(BrowserWindowInterface* browser,
                     const std::string& workspace_id) {
  if (!browser) {
    return false;
  }

  HeliumWorkspacesService* const service =
      HeliumWorkspacesService::GetForProfile(browser->GetProfile());
  if (!service || !service->HasWorkspace(workspace_id)) {
    return false;
  }

  TabStripModel* const model = browser->GetTabStripModel();
  if (!model) {
    return false;
  }

  service->SetActiveWorkspaceId(browser, workspace_id);

  std::vector<tabs::TabInterface*> tabs =
      GetTabsForWorkspace(model, workspace_id, /*include_pins=*/false);
  if (tabs.empty()) {
    chrome::AddTabAt(browser, GURL(), /*index=*/-1, /*foreground=*/true);
    return true;
  }

  const auto most_recent = std::ranges::max_element(
      tabs, {}, [](tabs::TabInterface* tab) { return tab->GetLastActiveTime(); });
  model->ActivateTab(*most_recent);
  return true;
}

}  // namespace helium_workspaces
