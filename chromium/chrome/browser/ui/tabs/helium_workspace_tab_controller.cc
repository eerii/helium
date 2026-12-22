// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/tabs/helium_workspace_tab_controller.h"

#include <map>
#include <string>
#include <utility>

#include "base/check.h"
#include "base/containers/map_util.h"
#include "base/functional/bind.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/sessions/session_service.h"
#include "chrome/browser/sessions/session_service_factory.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/helium_workspaces_service.h"
#include "chrome/browser/ui/tabs/helium_workspaces_util.h"
#include "components/sessions/content/session_tab_helper.h"
#include "components/sessions/core/session_id.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_contents_user_data.h"

namespace helium_workspaces {

namespace {

// Carries a restored tab's workspace id until its controller is created.
class RestoredWorkspaceState
    : public content::WebContentsUserData<RestoredWorkspaceState> {
 public:
  ~RestoredWorkspaceState() override = default;

  const std::string& workspace_id() const { return workspace_id_; }

 private:
  friend class content::WebContentsUserData<RestoredWorkspaceState>;

  RestoredWorkspaceState(content::WebContents* contents,
                         std::string workspace_id)
      : content::WebContentsUserData<RestoredWorkspaceState>(*contents),
        workspace_id_(std::move(workspace_id)) {}

  const std::string workspace_id_;

  WEB_CONTENTS_USER_DATA_KEY_DECL();
};

WEB_CONTENTS_USER_DATA_KEY_IMPL(RestoredWorkspaceState);

std::string FindSessionValue(
    const std::map<std::string, std::string>& extra_data) {
  const std::string* const value =
      base::FindOrNull(extra_data, kWorkspaceSessionKey);
  return value ? *value : std::string();
}

}  // namespace

DEFINE_USER_DATA(HeliumWorkspaceTabController);

HeliumWorkspaceTabController::HeliumWorkspaceTabController(
    tabs::TabInterface& tab)
    : tab_(tab),
      scoped_unowned_user_data_(tab.GetUnownedUserDataHost(), *this) {
  content::WebContents* const contents = tab.GetContents();
  if (RestoredWorkspaceState* const state =
          RestoredWorkspaceState::FromWebContents(contents)) {
    workspace_id_ = state->workspace_id();
    contents->RemoveUserData(RestoredWorkspaceState::UserDataKey());
  }

  ResolveInitialWorkspace();

  tab_subscription_ = tab.RegisterDidInsert(base::BindRepeating(
      &HeliumWorkspaceTabController::DidInsert, base::Unretained(this)));
}

HeliumWorkspaceTabController::~HeliumWorkspaceTabController() = default;

// static
HeliumWorkspaceTabController* HeliumWorkspaceTabController::From(
    tabs::TabInterface* tab) {
  return tab ? Get(tab->GetUnownedUserDataHost()) : nullptr;
}

// static
void HeliumWorkspaceTabController::StashRestoredState(
    content::WebContents* contents,
    const std::map<std::string, std::string>& extra_data) {
  const std::string workspace_id = FindSessionValue(extra_data);
  if (!workspace_id.empty()) {
    RestoredWorkspaceState::CreateForWebContents(contents, workspace_id);
  }
}

// static
std::map<std::string, std::string>
HeliumWorkspaceTabController::GetSessionExtraData(
    content::WebContents* contents) {
  HeliumWorkspaceTabController* const controller =
      From(tabs::TabInterface::MaybeGetFromContents(contents));
  if (!controller || controller->workspace_id().empty()) {
    return {};
  }

  return {{kWorkspaceSessionKey, controller->workspace_id()}};
}

void HeliumWorkspaceTabController::SetWorkspaceId(
    const std::string& workspace_id) {
  BrowserWindowInterface* const browser = tab_->GetBrowserWindowInterface();
  HeliumWorkspacesService* const service =
      browser ? HeliumWorkspacesService::GetForProfile(browser->GetProfile())
              : nullptr;
  std::string next = workspace_id;
  if (service && !service->HasWorkspace(next)) {
    next = service->GetDefaultWorkspaceId();
  }
  if (next.empty() || next == workspace_id_) {
    return;
  }
  workspace_id_ = std::move(next);
  PersistSessionData();
}

void HeliumWorkspaceTabController::DidInsert(tabs::TabInterface* tab) {
  PersistSessionData();
}

void HeliumWorkspaceTabController::PersistSessionData() {
  content::WebContents* const contents = tab_->GetContents();
  if (!contents) {
    return;
  }
  SessionService* const session_service = SessionServiceFactory::GetForProfile(
      Profile::FromBrowserContext(contents->GetBrowserContext()));
  if (!session_service) {
    return;
  }

  const SessionID window_id =
      sessions::SessionTabHelper::IdForWindowContainingTab(contents);
  const SessionID tab_id = sessions::SessionTabHelper::IdForTab(contents);
  if (!window_id.is_valid() || !tab_id.is_valid()) {
    return;
  }

  session_service->AddTabExtraData(window_id, tab_id, kWorkspaceSessionKey,
                                  workspace_id_);
}

void HeliumWorkspaceTabController::ResolveInitialWorkspace() {
  BrowserWindowInterface* const browser = tab_->GetBrowserWindowInterface();
  HeliumWorkspacesService* const service =
      browser ? HeliumWorkspacesService::GetForProfile(browser->GetProfile())
              : nullptr;

  if (!workspace_id_.empty()) {
    if (!service || service->HasWorkspace(workspace_id_)) {
      PersistSessionData();
      return;
    }
    // A restored tab from a deleted workspace belongs to the default one.
    workspace_id_ = service->GetDefaultWorkspaceId();
  } else if (service) {
    const std::string active =
        browser ? service->GetActiveWorkspaceId(browser) : std::string();
    workspace_id_ = service->HasWorkspace(active)
                        ? active
                        : service->GetDefaultWorkspaceId();
  }
  PersistSessionData();
}

}  // namespace helium_workspaces
