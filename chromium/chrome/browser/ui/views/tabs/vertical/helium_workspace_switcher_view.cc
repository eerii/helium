// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/helium_workspace_switcher_view.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/task/sequenced_task_runner.h"
#include "cc/paint/paint_flags.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/helium_workspaces_service.h"
#include "chrome/browser/ui/tabs/helium_workspaces_util.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/base_window.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/color/color_id.h"
#include "ui/color/color_provider.h"
#include "ui/events/event.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/point.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/geometry/rect_f.h"
#include "ui/gfx/geometry/size.h"
#include "ui/views/controls/button/button.h"
#include "ui/views/controls/label.h"
#include "ui/views/controls/menu/menu_runner.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/view_class_properties.h"
#include "ui/views/window/dialog_delegate.h"

namespace {

using helium_workspaces::HeliumWorkspacesService;
using helium_workspaces::Workspace;

constexpr int kMarkerSize = 24;
constexpr int kBackdropSize = 18;
constexpr int kDeleteCommandId = 2;
constexpr int kColorCommandBase = 100;

// Paints a workspace dot (or the add button) without a Label, so subpixel
// text rendering never touches the bar.
class HeliumWorkspaceButton : public views::Button {
 public:
  METADATA_HEADER(HeliumWorkspaceButton, views::Button)

 public:
  HeliumWorkspaceButton(PressedCallback callback,
                        SkColor color,
                        bool active,
                        bool is_add)
      : views::Button(std::move(callback)),
        color_(color),
        active_(active),
        is_add_(is_add) {
    SetPreferredSize(gfx::Size(kMarkerSize, kMarkerSize));
    SetFocusBehavior(FocusBehavior::ALWAYS);
    SetInstallFocusRingOnFocus(false);
  }

  void SetActive(bool active) {
    if (active_ != active) {
      active_ = active;
      SchedulePaint();
    }
  }

  void SetColor(SkColor color) {
    if (color_ != color) {
      color_ = color;
      SchedulePaint();
    }
  }

  void PaintButtonContents(gfx::Canvas* canvas) override {
    const gfx::Rect bounds = GetLocalBounds();
    const gfx::Point center = bounds.CenterPoint();
    const bool hovered = GetState() == STATE_HOVERED;
    const bool pressed = GetState() == STATE_PRESSED;
    const ui::ColorProvider* const provider = GetColorProvider();

    if (is_add_) {
      const SkColor icon = provider ? provider->GetColor(ui::kColorIcon)
                                    : SkColorSetRGB(0x80, 0x86, 0x8B);
      if (hovered || pressed) {
        cc::PaintFlags backdrop;
        backdrop.setAntiAlias(true);
        backdrop.setColor(provider
                              ? provider->GetColor(
                                    ui::kColorSubtleEmphasisBackground)
                              : SkColorSetA(icon, 0x22));
        canvas->DrawRoundRect(
            gfx::RectF(center.x() - kBackdropSize / 2.0f,
                       center.y() - kBackdropSize / 2.0f, kBackdropSize,
                       kBackdropSize),
            6.0f, backdrop);
      }
      cc::PaintFlags plus;
      plus.setAntiAlias(true);
      plus.setColor(icon);
      plus.setStrokeWidth(2.0f);
      plus.setStyle(cc::PaintFlags::kStroke_Style);
      plus.setStrokeCap(cc::PaintFlags::kRound_Cap);
      constexpr int kPlusHalf = 5;
      canvas->DrawLine(gfx::Point(center.x() - kPlusHalf, center.y()),
                       gfx::Point(center.x() + kPlusHalf, center.y()), plus);
      canvas->DrawLine(gfx::Point(center.x(), center.y() - kPlusHalf),
                       gfx::Point(center.x(), center.y() + kPlusHalf), plus);
    } else {
      if (pressed || hovered || active_) {
        cc::PaintFlags backdrop;
        backdrop.setAntiAlias(true);
        int alpha = active_ ? (pressed ? 0x80 : (hovered ? 0x60 : 0x40))
                            : (pressed ? 0x55 : 0x22);
        backdrop.setColor(SkColorSetA(color_, alpha));
        canvas->DrawRoundRect(
            gfx::RectF(center.x() - kBackdropSize / 2.0f,
                       center.y() - kBackdropSize / 2.0f, kBackdropSize,
                       kBackdropSize),
            6.0f, backdrop);
      }
      cc::PaintFlags dot;
      dot.setAntiAlias(true);
      dot.setColor(color_);
      canvas->DrawCircle(center, active_ ? 6.0f : 5.0f, dot);
    }

    if (HasFocus()) {
      cc::PaintFlags ring;
      ring.setAntiAlias(true);
      ring.setColor(provider ? provider->GetColor(
                                   ui::kColorFocusableBorderFocused)
                             : SkColorSetRGB(0x3B, 0x82, 0xF6));
      ring.setStrokeWidth(2.0f);
      ring.setStyle(cc::PaintFlags::kStroke_Style);
      canvas->DrawRoundRect(gfx::RectF(2, 2, bounds.width() - 4,
                                       bounds.height() - 4),
                            6.0f, ring);
    }
  }

  bool OnMousePressed(const ui::MouseEvent& event) override {
    // Middle click on a workspace dot must not close tabs.
    if (event.IsOnlyMiddleMouseButton()) {
      return false;
    }
    return views::Button::OnMousePressed(event);
  }

  void OnFocus() override {
    views::Button::OnFocus();
    SchedulePaint();
  }

  void OnBlur() override {
    views::Button::OnBlur();
    SchedulePaint();
  }

 private:
  SkColor color_;
  bool active_;
  const bool is_add_;
};

BEGIN_METADATA(HeliumWorkspaceButton)
END_METADATA

std::unique_ptr<views::DialogDelegate> CreateDeleteWorkspaceDialog(
    const std::u16string& title,
    const std::u16string& message,
    base::OnceClosure callback) {
  auto content = std::make_unique<views::View>();
  content->SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical, gfx::Insets(16), 0));
  content->AddChildView(std::make_unique<views::Label>(message));

  auto delegate = std::make_unique<views::DialogDelegate>();
  delegate->SetTitle(title);
  delegate->SetButtons(static_cast<int>(ui::mojom::DialogButton::kOk) |
                       static_cast<int>(ui::mojom::DialogButton::kCancel));
  delegate->SetAcceptCallback(std::move(callback));
  delegate->SetContentsView(std::move(content));
  return delegate;
}

}  // namespace

HeliumWorkspaceSwitcherView::HeliumWorkspaceSwitcherView(
    BrowserWindowInterface* browser)
    : browser_(browser) {
  SetOrientation(views::LayoutOrientation::kHorizontal);
  SetMainAxisAlignment(views::LayoutAlignment::kCenter);
  SetCrossAxisAlignment(views::LayoutAlignment::kCenter);
  SetInteriorMargin(gfx::Insets::VH(2, 4));

  buttons_container_ = AddChildView(std::make_unique<views::FlexLayoutView>());
  buttons_container_->SetOrientation(views::LayoutOrientation::kHorizontal);
  buttons_container_->SetMainAxisAlignment(views::LayoutAlignment::kCenter);
  buttons_container_->SetCrossAxisAlignment(views::LayoutAlignment::kCenter);

  const std::u16string add_name =
      l10n_util::GetStringUTF16(IDS_WORKSPACE_NEW);
  auto add_button = std::make_unique<HeliumWorkspaceButton>(
      base::BindRepeating(&HeliumWorkspaceSwitcherView::OnAddWorkspacePressed,
                          base::Unretained(this)),
      SkColor(), /*active=*/false, /*is_add=*/true);
  add_button->SetTooltipText(add_name);
  add_button->SetAccessibleName(add_name);
  add_button->SetProperty(views::kMarginsKey, gfx::Insets::VH(0, 2));
  add_button_ = AddChildView(std::move(add_button));

  HeliumWorkspacesService* const service =
      HeliumWorkspacesService::GetForProfile(browser_->GetProfile());
  workspaces_subscription_ = service->RegisterOnWorkspacesChanged(
      base::BindRepeating(&HeliumWorkspaceSwitcherView::ScheduleRebuildButtons,
                          base::Unretained(this)));
  active_workspace_subscription_ =
      service->RegisterOnActiveWorkspaceChanged(base::BindRepeating(
          [](HeliumWorkspaceSwitcherView* view, BrowserWindowInterface* browser,
             const std::string&) {
            if (browser == view->browser_) {
              view->UpdateActiveState();
            }
          },
          base::Unretained(this)));

  RebuildButtons();
}

HeliumWorkspaceSwitcherView::~HeliumWorkspaceSwitcherView() = default;

void HeliumWorkspaceSwitcherView::ScheduleRebuildButtons() {
  if (rebuild_scheduled_) {
    return;
  }
  rebuild_scheduled_ = true;
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(&HeliumWorkspaceSwitcherView::RebuildButtons,
                                weak_factory_.GetWeakPtr()));
}

void HeliumWorkspaceSwitcherView::RebuildButtons() {
  rebuild_scheduled_ = false;
  // Clear raw pointers before removing the child views they refer to.
  workspace_buttons_.clear();
  buttons_container_->RemoveAllChildViews();

  HeliumWorkspacesService* const service =
      HeliumWorkspacesService::GetForProfile(browser_->GetProfile());
  const std::string active_id = service->GetActiveWorkspaceId(browser_);
  for (const Workspace& workspace : service->workspaces()) {
    const std::string workspace_id = workspace.id;
    const std::u16string name =
        helium_workspaces::GetWorkspaceColorName(workspace.color);
    auto button = std::make_unique<HeliumWorkspaceButton>(
        base::BindRepeating(&HeliumWorkspaceSwitcherView::OnWorkspacePressed,
                            base::Unretained(this), workspace_id),
        helium_workspaces::GetWorkspaceColor(workspace.color),
        workspace.id == active_id, /*is_add=*/false);
    button->SetTooltipText(name);
    button->SetAccessibleName(name);
    button->SetProperty(views::kMarginsKey, gfx::Insets::VH(0, 2));
    button->set_context_menu_controller(this);
    workspace_buttons_.push_back(
        buttons_container_->AddChildView(std::move(button)));
  }
  UpdateActiveState();
}

void HeliumWorkspaceSwitcherView::UpdateActiveState() {
  HeliumWorkspacesService* const service =
      HeliumWorkspacesService::GetForProfile(browser_->GetProfile());
  const std::vector<Workspace>& workspaces = service->workspaces();
  const std::string active_id = service->GetActiveWorkspaceId(browser_);
  for (size_t index = 0; index < workspace_buttons_.size() &&
                         index < workspaces.size();
       ++index) {
    auto* const button = static_cast<HeliumWorkspaceButton*>(
        workspace_buttons_[index].get());
    button->SetColor(
        helium_workspaces::GetWorkspaceColor(workspaces[index].color));
    button->SetActive(workspaces[index].id == active_id);
  }
}

void HeliumWorkspaceSwitcherView::OnWorkspacePressed(
    const std::string& workspace_id) {
  helium_workspaces::SwitchWorkspace(browser_, workspace_id);
}

void HeliumWorkspaceSwitcherView::OnAddWorkspacePressed() {
  HeliumWorkspacesService* const service =
      HeliumWorkspacesService::GetForProfile(browser_->GetProfile());
  helium_workspaces::SwitchWorkspace(browser_, service->AddWorkspace());
}

void HeliumWorkspaceSwitcherView::ShowContextMenuForViewImpl(
    views::View* source,
    const gfx::Point& point,
    ui::mojom::MenuSourceType source_type) {
  size_t index = 0;
  for (; index < workspace_buttons_.size(); ++index) {
    if (static_cast<views::View*>(workspace_buttons_[index].get()) == source) {
      break;
    }
  }
  HeliumWorkspacesService* const service =
      HeliumWorkspacesService::GetForProfile(browser_->GetProfile());
  if (index >= workspace_buttons_.size() ||
      index >= service->workspaces().size()) {
    return;
  }
  ShowWorkspaceContextMenu(service->workspaces()[index].id, source, point);
}

void HeliumWorkspaceSwitcherView::ShowWorkspaceContextMenu(
    const std::string& workspace_id,
    views::View* source,
    const gfx::Point& point) {
  context_workspace_id_ = workspace_id;
  context_menu_runner_.reset();
  context_menu_model_ = std::make_unique<ui::SimpleMenuModel>(this);
  color_menu_model_ = std::make_unique<ui::SimpleMenuModel>(this);
  const std::vector<std::string>& palette =
      helium_workspaces::GetColorPalette();
  for (size_t index = 0; index < palette.size(); ++index) {
    color_menu_model_->AddItem(
        kColorCommandBase + static_cast<int>(index),
        helium_workspaces::GetWorkspaceColorName(palette[index]));
  }
  context_menu_model_->AddSubMenu(
      kColorCommandBase - 1,
      l10n_util::GetStringUTF16(IDS_WORKSPACE_CONTEXT_COLOR),
      color_menu_model_.get());
  context_menu_model_->AddItem(
      kDeleteCommandId,
      l10n_util::GetStringUTF16(IDS_WORKSPACE_CONTEXT_DELETE));

  const int32_t flags =
      views::MenuRunner::HAS_MNEMONICS | views::MenuRunner::CONTEXT_MENU;
  context_menu_runner_ = std::make_unique<views::MenuRunner>(
      context_menu_model_.get(), flags);
  context_menu_runner_->RunMenuAt(source->GetWidget(), nullptr,
                                  gfx::Rect(point, gfx::Size()),
                                  views::MenuAnchorPosition::kTopLeft,
                                  ui::mojom::MenuSourceType::kMouse);
}

void HeliumWorkspaceSwitcherView::ShowDeleteDialog(
    const std::string& workspace_id) {
  HeliumWorkspacesService* const service =
      HeliumWorkspacesService::GetForProfile(browser_->GetProfile());
  if (!service->FindWorkspace(workspace_id)) {
    return;
  }

  auto dialog = CreateDeleteWorkspaceDialog(
      l10n_util::GetStringUTF16(IDS_WORKSPACE_DELETE_TITLE),
      l10n_util::GetStringUTF16(IDS_WORKSPACE_DELETE_MESSAGE),
      base::BindOnce(
          [](base::WeakPtr<HeliumWorkspacesService> service,
             const std::string& id) {
            if (service) {
              service->DeleteWorkspace(id);
            }
          },
          service->GetWeakPtr(), workspace_id));
  views::DialogDelegate::CreateDialogWidget(
      dialog.release(), browser_->GetWindow()->GetNativeWindow(), nullptr)
      ->Show();
}

void HeliumWorkspaceSwitcherView::ExecuteCommand(int command_id,
                                                 int event_flags) {
  HeliumWorkspacesService* const service =
      HeliumWorkspacesService::GetForProfile(browser_->GetProfile());
  if (command_id == kDeleteCommandId) {
    ShowDeleteDialog(context_workspace_id_);
    return;
  }

  const int color_index = command_id - kColorCommandBase;
  const std::vector<std::string>& palette =
      helium_workspaces::GetColorPalette();
  if (color_index >= 0 && static_cast<size_t>(color_index) < palette.size()) {
    service->RecolorWorkspace(context_workspace_id_,
                              palette[static_cast<size_t>(color_index)]);
  }
}

bool HeliumWorkspaceSwitcherView::IsCommandIdChecked(int command_id) const {
  const int color_index = command_id - kColorCommandBase;
  const std::vector<std::string>& palette =
      helium_workspaces::GetColorPalette();
  if (color_index < 0 || static_cast<size_t>(color_index) >= palette.size()) {
    return false;
  }
  HeliumWorkspacesService* const service =
      HeliumWorkspacesService::GetForProfile(browser_->GetProfile());
  const Workspace* const workspace =
      service ? service->FindWorkspace(context_workspace_id_) : nullptr;
  return workspace && workspace->color == palette[color_index];
}

bool HeliumWorkspaceSwitcherView::IsCommandIdEnabled(int command_id) const {
  if (command_id == kDeleteCommandId) {
    HeliumWorkspacesService* const service =
        HeliumWorkspacesService::GetForProfile(browser_->GetProfile());
    return service && service->workspaces().size() > 1;
  }
  return true;
}

BEGIN_METADATA(HeliumWorkspaceSwitcherView)
END_METADATA
