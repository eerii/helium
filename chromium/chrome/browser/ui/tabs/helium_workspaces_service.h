// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_TABS_HELIUM_WORKSPACES_SERVICE_H_
#define CHROME_BROWSER_UI_TABS_HELIUM_WORKSPACES_SERVICE_H_

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "base/callback_list.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/scoped_observation.h"
#include "chrome/browser/profiles/profile_keyed_service_factory.h"
#include "chrome/browser/ui/browser_window/public/browser_collection_observer.h"
#include "components/keyed_service/core/keyed_service.h"

class BrowserWindowInterface;
class PrefService;
class Profile;
class ProfileBrowserCollection;

namespace content {
class BrowserContext;
}  // namespace content

namespace user_prefs {
class PrefRegistrySyncable;
}  // namespace user_prefs

namespace helium_workspaces {

// A workspace of a profile, shown as a colored dot. Tabs and pins refer to it
// by id.
struct Workspace {
  std::string id;
  std::string color;
};

// Owns the profile's workspace list and the active workspace of each window.
// Workspace metadata is kept in profile prefs so that it survives restarts.
class HeliumWorkspacesService : public KeyedService,
                                public BrowserCollectionObserver {
 public:
  HeliumWorkspacesService(Profile* profile, PrefService* prefs);
  HeliumWorkspacesService(const HeliumWorkspacesService&) = delete;
  HeliumWorkspacesService& operator=(const HeliumWorkspacesService&) = delete;
  ~HeliumWorkspacesService() override;

  static HeliumWorkspacesService* GetForProfile(Profile* profile);
  static void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry);
  base::WeakPtr<HeliumWorkspacesService> GetWeakPtr() {
    return weak_factory_.GetWeakPtr();
  }
  static std::string CreateWorkspaceId();

  const std::vector<Workspace>& workspaces() const { return workspaces_; }
  const Workspace* FindWorkspace(const std::string& id) const;
  Workspace* FindWorkspace(const std::string& id);
  bool HasWorkspace(const std::string& id) const;

  // The default workspace used by new windows and restored tabs without a
  // workspace.
  std::string GetDefaultWorkspaceId() const;

  // Creates a workspace with the next palette color and returns its id.
  std::string AddWorkspace();
  bool RecolorWorkspace(const std::string& id, const std::string& color);
  // Moves the workspace's tabs to the first remaining workspace and removes
  // it. The last workspace cannot be removed.
  bool DeleteWorkspace(const std::string& id);

  // Per-window active workspace.
  std::string GetActiveWorkspaceId(BrowserWindowInterface* browser) const;
  void SetActiveWorkspaceId(BrowserWindowInterface* browser,
                            const std::string& workspace_id);

  using WorkspacesChangedCallback = base::RepeatingClosure;
  base::CallbackListSubscription RegisterOnWorkspacesChanged(
      WorkspacesChangedCallback callback);
  using ActiveWorkspaceChangedCallback =
      base::RepeatingCallback<void(BrowserWindowInterface*, const std::string&)>;
  base::CallbackListSubscription RegisterOnActiveWorkspaceChanged(
      ActiveWorkspaceChangedCallback callback);

 private:
  // BrowserCollectionObserver:
  void OnBrowserCreated(BrowserWindowInterface* browser) override;
  void OnBrowserClosed(BrowserWindowInterface* browser) override;

  void LoadFromPrefs();
  void SaveToPrefs();
  void PersistActiveWorkspace(BrowserWindowInterface* browser);
  std::string NextColor() const;
  void NotifyWorkspacesChanged();

  const raw_ptr<Profile> profile_;
  const raw_ptr<PrefService> prefs_;
  std::vector<Workspace> workspaces_;
  std::map<BrowserWindowInterface*, std::string> active_workspace_ids_;

  base::RepeatingCallbackList<void()> on_workspaces_changed_callback_list_;
  base::RepeatingCallbackList<void(BrowserWindowInterface*,
                                   const std::string&)>
      on_active_workspace_changed_callback_list_;

  base::ScopedObservation<ProfileBrowserCollection, BrowserCollectionObserver>
      browser_collection_observation_{this};

  base::WeakPtrFactory<HeliumWorkspacesService> weak_factory_{this};
};

// Factory for HeliumWorkspacesService.
class HeliumWorkspacesServiceFactory : public ProfileKeyedServiceFactory {
 public:
  static HeliumWorkspacesService* GetForProfile(Profile* profile);
  static HeliumWorkspacesServiceFactory* GetInstance();

 private:
  friend base::NoDestructor<HeliumWorkspacesServiceFactory>;

  HeliumWorkspacesServiceFactory();
  ~HeliumWorkspacesServiceFactory() override;

  // BrowserContextKeyedServiceFactory:
  std::unique_ptr<KeyedService> BuildServiceInstanceForBrowserContext(
      content::BrowserContext* context) const override;
  bool ServiceIsCreatedWithBrowserContext() const override;
};

}  // namespace helium_workspaces

#endif  // CHROME_BROWSER_UI_TABS_HELIUM_WORKSPACES_SERVICE_H_
