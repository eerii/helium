// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_TABS_HELIUM_WORKSPACE_TAB_CONTROLLER_H_
#define CHROME_BROWSER_UI_TABS_HELIUM_WORKSPACE_TAB_CONTROLLER_H_

#include <map>
#include <string>

#include "base/callback_list.h"
#include "base/memory/raw_ref.h"
#include "ui/base/unowned_user_data/scoped_unowned_user_data.h"

namespace content {
class WebContents;
}  // namespace content

namespace tabs {
class TabInterface;
}  // namespace tabs

namespace helium_workspaces {

// Persistent workspace assignment of a tab. Kept on the tab so it survives
// discards, and mirrored into session extra data.
class HeliumWorkspaceTabController {
 public:
  DECLARE_USER_DATA(HeliumWorkspaceTabController);

  explicit HeliumWorkspaceTabController(tabs::TabInterface& tab);
  HeliumWorkspaceTabController(const HeliumWorkspaceTabController&) = delete;
  HeliumWorkspaceTabController& operator=(const HeliumWorkspaceTabController&) =
      delete;
  ~HeliumWorkspaceTabController();

  static HeliumWorkspaceTabController* From(tabs::TabInterface* tab);

  // Holds the workspace id from a restored tab's extra_data until the tab's
  // controller is created.
  static void StashRestoredState(
      content::WebContents* contents,
      const std::map<std::string, std::string>& extra_data);

  // Returns the workspace id for the tab holding contents, or an empty map if
  // it has none.
  static std::map<std::string, std::string> GetSessionExtraData(
      content::WebContents* contents);

  tabs::TabInterface& tab() { return *tab_; }
  const std::string& workspace_id() const { return workspace_id_; }

  // Assigns the tab to a workspace. A missing workspace falls back to the
  // profile's default workspace.
  void SetWorkspaceId(const std::string& workspace_id);

 private:
  void ResolveInitialWorkspace();

  // Delay writing to the session until the tab is valid, so restored and
  // newly created tabs both record their workspace.
  void DidInsert(tabs::TabInterface* tab);
  void PersistSessionData();

  const raw_ref<tabs::TabInterface> tab_;
  std::string workspace_id_;

  base::CallbackListSubscription tab_subscription_;

  ui::ScopedUnownedUserData<HeliumWorkspaceTabController>
      scoped_unowned_user_data_;
};

}  // namespace helium_workspaces

#endif  // CHROME_BROWSER_UI_TABS_HELIUM_WORKSPACE_TAB_CONTROLLER_H_
