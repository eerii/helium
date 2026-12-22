// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/tabs/helium_workspaces_service.h"

#include <algorithm>
#include <map>
#include <optional>
#include <utility>

#include "base/functional/bind.h"
#include "base/uuid.h"
#include "base/values.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/sessions/session_service.h"
#include "chrome/browser/sessions/session_service_factory.h"
#include "chrome/browser/ui/browser_manager_service_factory.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/profile_browser_collection.h"
#include "chrome/browser/ui/tabs/helium_workspace_tab_controller.h"
#include "chrome/browser/ui/tabs/helium_workspaces_util.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/common/pref_names.h"
#include "components/pref_registry/pref_registry_syncable.h"
#include "components/prefs/pref_service.h"
#include "components/tabs/public/tab_interface.h"

namespace helium_workspaces {

namespace {

constexpr char kIdKey[] = "id";
constexpr char kColorKey[] = "color";
constexpr char kDefaultColor[] = "blue";

}  // namespace

HeliumWorkspacesService::HeliumWorkspacesService(Profile* profile,
                                                 PrefService* prefs)
    : profile_(profile), prefs_(prefs) {
  LoadFromPrefs();

  if (profile_) {
    if (ProfileBrowserCollection* const browsers =
            ProfileBrowserCollection::GetForProfile(profile_)) {
      browsers->ForEach([this](BrowserWindowInterface* browser) {
        OnBrowserCreated(browser);
        return true;
      });
      browser_collection_observation_.Observe(browsers);
    }
  }
}

HeliumWorkspacesService::~HeliumWorkspacesService() = default;

// static
HeliumWorkspacesService* HeliumWorkspacesService::GetForProfile(
    Profile* profile) {
  return HeliumWorkspacesServiceFactory::GetForProfile(profile);
}

// static
void HeliumWorkspacesService::RegisterProfilePrefs(
    user_prefs::PrefRegistrySyncable* registry) {
  registry->RegisterListPref(prefs::kHeliumWorkspaces);
}

// static
std::string HeliumWorkspacesService::CreateWorkspaceId() {
  return base::Uuid::GenerateRandomV4().AsLowercaseString();
}

void HeliumWorkspacesService::LoadFromPrefs() {
  if (prefs_) {
    const base::ListValue* const list =
        &prefs_->GetList(prefs::kHeliumWorkspaces);
    for (const base::Value& entry : *list) {
      const base::DictValue* const dict = entry.GetIfDict();
      if (!dict) {
        continue;
      }

      const std::string* const id = dict->FindString(kIdKey);
      if (!id || id->empty() ||
          std::ranges::any_of(workspaces_, [&](const Workspace& workspace) {
            return workspace.id == *id;
          })) {
        continue;
      }

      Workspace workspace;
      workspace.id = *id;
      workspace.color = dict->FindString(kColorKey)
                            ? *dict->FindString(kColorKey)
                            : kDefaultColor;
      workspaces_.push_back(std::move(workspace));
    }
  }

  if (workspaces_.empty()) {
    // Profiles created before workspaces existed start with a single workspace,
    // which all of their tabs fall back to.
    workspaces_.push_back({CreateWorkspaceId(), kDefaultColor});
    SaveToPrefs();
  }
}

void HeliumWorkspacesService::SaveToPrefs() {
  if (!prefs_) {
    return;
  }

  base::ListValue list;
  for (const Workspace& workspace : workspaces_) {
    base::DictValue entry;
    entry.Set(kIdKey, workspace.id);
    entry.Set(kColorKey, workspace.color);
    list.Append(std::move(entry));
  }
  prefs_->SetList(prefs::kHeliumWorkspaces, std::move(list));
  prefs_->CommitPendingWrite();
}

const Workspace* HeliumWorkspacesService::FindWorkspace(
    const std::string& id) const {
  const auto it = std::ranges::find(workspaces_, id, &Workspace::id);
  return it == workspaces_.end() ? nullptr : &*it;
}

Workspace* HeliumWorkspacesService::FindWorkspace(const std::string& id) {
  const auto it = std::ranges::find(workspaces_, id, &Workspace::id);
  return it == workspaces_.end() ? nullptr : &*it;
}

bool HeliumWorkspacesService::HasWorkspace(const std::string& id) const {
  return FindWorkspace(id) != nullptr;
}

std::string HeliumWorkspacesService::GetDefaultWorkspaceId() const {
  return workspaces_.front().id;
}

std::string HeliumWorkspacesService::NextColor() const {
  const std::vector<std::string>& palette = GetColorPalette();
  for (const std::string& color : palette) {
    const bool used = std::ranges::any_of(workspaces_, [&](const Workspace& w) {
      return w.color == color;
    });
    if (!used) {
      return color;
    }
  }

  return palette[workspaces_.size() % palette.size()];
}

std::string HeliumWorkspacesService::AddWorkspace() {
  Workspace workspace;
  workspace.id = CreateWorkspaceId();
  workspace.color = NextColor();

  const std::string id = workspace.id;
  workspaces_.push_back(std::move(workspace));
  SaveToPrefs();
  NotifyWorkspacesChanged();
  return id;
}

bool HeliumWorkspacesService::RecolorWorkspace(const std::string& id,
                                               const std::string& color) {
  if (color.empty()) {
    return false;
  }

  Workspace* const workspace = FindWorkspace(id);
  if (!workspace || workspace->color == color) {
    return false;
  }

  workspace->color = color;
  SaveToPrefs();
  NotifyWorkspacesChanged();
  return true;
}

bool HeliumWorkspacesService::DeleteWorkspace(const std::string& id) {
  if (workspaces_.size() <= 1 || !HasWorkspace(id)) {
    return false;
  }

  const std::string fallback = workspaces_.front().id == id
                                  ? workspaces_[1].id
                                  : workspaces_.front().id;

  // Move the workspace's tabs before removing it, so no tab refers to a
  // missing workspace.
  if (profile_) {
    if (ProfileBrowserCollection* const browsers =
            ProfileBrowserCollection::GetForProfile(profile_)) {
      browsers->ForEach([&](BrowserWindowInterface* browser) {
        TabStripModel* const model = browser->GetTabStripModel();
        for (int index = 0; index < model->count(); ++index) {
          tabs::TabInterface* const tab = model->GetTabAtIndex(index);
          if (GetWorkspaceId(tab) == id) {
            if (HeliumWorkspaceTabController* const controller =
                    HeliumWorkspaceTabController::From(tab)) {
              controller->SetWorkspaceId(fallback);
            }
          }
        }

        if (GetActiveWorkspaceId(browser) == id) {
          SetActiveWorkspaceId(browser, fallback);
        }
        return true;
      });
    }
  }

  std::erase_if(workspaces_, [&](const Workspace& workspace) {
    return workspace.id == id;
  });

  SaveToPrefs();
  NotifyWorkspacesChanged();
  return true;
}

std::string HeliumWorkspacesService::GetActiveWorkspaceId(
    BrowserWindowInterface* browser) const {
  if (browser) {
    const auto it = active_workspace_ids_.find(browser);
    if (it != active_workspace_ids_.end() && HasWorkspace(it->second)) {
      return it->second;
    }
  }

  return GetDefaultWorkspaceId();
}

void HeliumWorkspacesService::SetActiveWorkspaceId(
    BrowserWindowInterface* browser,
    const std::string& workspace_id) {
  if (!browser || !HasWorkspace(workspace_id)) {
    return;
  }

  std::string& active = active_workspace_ids_[browser];
  if (active == workspace_id) {
    return;
  }

  active = workspace_id;
  PersistActiveWorkspace(browser);
  on_active_workspace_changed_callback_list_.Notify(browser, workspace_id);
}

void HeliumWorkspacesService::OnBrowserCreated(
    BrowserWindowInterface* browser) {
  active_workspace_ids_.try_emplace(browser, GetDefaultWorkspaceId());
}

void HeliumWorkspacesService::OnBrowserClosed(
    BrowserWindowInterface* browser) {
  active_workspace_ids_.erase(browser);
}

void HeliumWorkspacesService::PersistActiveWorkspace(
    BrowserWindowInterface* browser) {
  if (!profile_ || !browser) {
    return;
  }
  SessionService* const session_service =
      SessionServiceFactory::GetForProfile(profile_);
  if (!session_service || !browser->GetSessionID().is_valid()) {
    return;
  }
  session_service->AddWindowExtraData(browser->GetSessionID(),
                                      kWorkspaceSessionKey,
                                      GetActiveWorkspaceId(browser));
}

base::CallbackListSubscription
HeliumWorkspacesService::RegisterOnWorkspacesChanged(
    WorkspacesChangedCallback callback) {
  return on_workspaces_changed_callback_list_.Add(std::move(callback));
}

base::CallbackListSubscription
HeliumWorkspacesService::RegisterOnActiveWorkspaceChanged(
    ActiveWorkspaceChangedCallback callback) {
  return on_active_workspace_changed_callback_list_.Add(std::move(callback));
}

void HeliumWorkspacesService::NotifyWorkspacesChanged() {
  on_workspaces_changed_callback_list_.Notify();
}

// static
HeliumWorkspacesService* HeliumWorkspacesServiceFactory::GetForProfile(
    Profile* profile) {
  return static_cast<HeliumWorkspacesService*>(
      GetInstance()->GetServiceForBrowserContext(profile, true));
}

// static
HeliumWorkspacesServiceFactory* HeliumWorkspacesServiceFactory::GetInstance() {
  static base::NoDestructor<HeliumWorkspacesServiceFactory> instance;
  return instance.get();
}

HeliumWorkspacesServiceFactory::HeliumWorkspacesServiceFactory()
    : ProfileKeyedServiceFactory(
          "HeliumWorkspacesService",
          ProfileSelections::Builder()
              .WithRegular(ProfileSelection::kOwnInstance)
              .WithGuest(ProfileSelection::kOwnInstance)
              .WithAshInternals(ProfileSelection::kOriginalOnly)
              .Build()) {
  DependsOn(BrowserManagerServiceFactory::GetInstance());
}

HeliumWorkspacesServiceFactory::~HeliumWorkspacesServiceFactory() = default;

std::unique_ptr<KeyedService>
HeliumWorkspacesServiceFactory::BuildServiceInstanceForBrowserContext(
    content::BrowserContext* context) const {
  Profile* const profile = Profile::FromBrowserContext(context);
  if (profile->IsOffTheRecord()) {
    return std::make_unique<HeliumWorkspacesService>(profile, nullptr);
  }
  return std::make_unique<HeliumWorkspacesService>(profile,
                                                   profile->GetPrefs());
}

bool HeliumWorkspacesServiceFactory::ServiceIsCreatedWithBrowserContext()
    const {
  return true;
}

}  // namespace helium_workspaces
