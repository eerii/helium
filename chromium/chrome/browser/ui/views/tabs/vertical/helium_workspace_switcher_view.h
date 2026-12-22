// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_HELIUM_WORKSPACE_SWITCHER_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_HELIUM_WORKSPACE_SWITCHER_VIEW_H_

#include <memory>
#include <string>
#include <vector>

#include "base/callback_list.h"
#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/menus/simple_menu_model.h"
#include "ui/views/context_menu_controller.h"
#include "ui/views/layout/flex_layout_view.h"

class BrowserWindowInterface;

namespace views {
class Button;
class MenuRunner;
class View;
}  // namespace views

// The workspace bar at the bottom of the vertical tab strip. Shows a colored
// dot for each workspace, highlights the active one, and offers a plus button
// for creating a workspace. Right-click opens color and delete actions.
class HeliumWorkspaceSwitcherView : public views::FlexLayoutView,
                                    public ui::SimpleMenuModel::Delegate,
                                    public views::ContextMenuController {
  METADATA_HEADER(HeliumWorkspaceSwitcherView, views::FlexLayoutView)

 public:
  explicit HeliumWorkspaceSwitcherView(BrowserWindowInterface* browser);
  HeliumWorkspaceSwitcherView(const HeliumWorkspaceSwitcherView&) = delete;
  HeliumWorkspaceSwitcherView& operator=(const HeliumWorkspaceSwitcherView&) =
      delete;
  ~HeliumWorkspaceSwitcherView() override;

  // ui::SimpleMenuModel::Delegate:
  void ExecuteCommand(int command_id, int event_flags) override;
  bool IsCommandIdChecked(int command_id) const override;
  bool IsCommandIdEnabled(int command_id) const override;

  // views::ContextMenuController:
  void ShowContextMenuForViewImpl(views::View* source,
                                  const gfx::Point& point,
                                  ui::mojom::MenuSourceType source_type) override;

 private:
  void ScheduleRebuildButtons();
  void RebuildButtons();
  void UpdateActiveState();
  void OnWorkspacePressed(const std::string& workspace_id);
  void OnAddWorkspacePressed();
  void ShowWorkspaceContextMenu(const std::string& workspace_id,
                                views::View* source,
                                const gfx::Point& point);
  void ShowDeleteDialog(const std::string& workspace_id);

  raw_ptr<BrowserWindowInterface> browser_;
  raw_ptr<views::FlexLayoutView> buttons_container_ = nullptr;
  raw_ptr<views::Button> add_button_ = nullptr;
  std::vector<raw_ptr<views::Button>> workspace_buttons_;
  bool rebuild_scheduled_ = false;

  std::string context_workspace_id_;
  std::unique_ptr<ui::SimpleMenuModel> context_menu_model_;
  std::unique_ptr<ui::SimpleMenuModel> color_menu_model_;
  std::unique_ptr<views::MenuRunner> context_menu_runner_;

  base::CallbackListSubscription workspaces_subscription_;
  base::CallbackListSubscription active_workspace_subscription_;
  base::WeakPtrFactory<HeliumWorkspaceSwitcherView> weak_factory_{this};
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_HELIUM_WORKSPACE_SWITCHER_VIEW_H_
