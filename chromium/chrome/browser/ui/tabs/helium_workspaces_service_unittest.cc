// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/tabs/helium_workspaces_service.h"

#include <string>

#include "base/values.h"
#include "chrome/common/pref_names.h"
#include "components/prefs/pref_service.h"
#include "components/sync_preferences/testing_pref_service_syncable.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace helium_workspaces {
namespace {

class HeliumWorkspacesServiceTest : public testing::Test {
 protected:
  HeliumWorkspacesServiceTest() {
    HeliumWorkspacesService::RegisterProfilePrefs(prefs_.registry());
  }

  sync_preferences::TestingPrefServiceSyncable prefs_;
};

TEST_F(HeliumWorkspacesServiceTest, MigrationCreatesDefaultWorkspace) {
  HeliumWorkspacesService service(nullptr, &prefs_);

  ASSERT_EQ(service.workspaces().size(), 1u);
  EXPECT_EQ(service.workspaces().front().color, "blue");
  EXPECT_EQ(service.GetDefaultWorkspaceId(), service.workspaces().front().id);
  EXPECT_TRUE(prefs_.HasPrefPath(prefs::kHeliumWorkspaces));
}

TEST_F(HeliumWorkspacesServiceTest, MigrationIgnoresOldNames) {
  base::ListValue legacy;
  base::DictValue entry;
  entry.Set("id", "old-id");
  entry.Set("name", "Old Name");
  entry.Set("color", "red");
  legacy.Append(std::move(entry));
  prefs_.SetList(prefs::kHeliumWorkspaces, std::move(legacy));

  HeliumWorkspacesService service(nullptr, &prefs_);
  ASSERT_EQ(service.workspaces().size(), 1u);
  EXPECT_EQ(service.workspaces().front().id, "old-id");
  EXPECT_EQ(service.workspaces().front().color, "red");
  EXPECT_EQ(service.GetDefaultWorkspaceId(), "old-id");

  EXPECT_TRUE(service.RecolorWorkspace("old-id", "green"));
  const base::ListValue& list = prefs_.GetList(prefs::kHeliumWorkspaces);
  ASSERT_EQ(list.size(), 1u);
  const base::DictValue* dict = list[0].GetIfDict();
  ASSERT_NE(dict, nullptr);
  const std::string* const color = dict->FindString("color");
  ASSERT_NE(color, nullptr);
  EXPECT_EQ(*color, "green");
  EXPECT_EQ(dict->FindString("name"), nullptr);
}

TEST_F(HeliumWorkspacesServiceTest, AddAndRecolor) {
  HeliumWorkspacesService service(nullptr, &prefs_);
  const std::string home_id = service.GetDefaultWorkspaceId();

  const std::string work_id = service.AddWorkspace();
  ASSERT_EQ(service.workspaces().size(), 2u);
  EXPECT_NE(service.FindWorkspace(home_id)->color,
            service.FindWorkspace(work_id)->color);

  EXPECT_TRUE(service.RecolorWorkspace(work_id, "green"));
  EXPECT_EQ(service.FindWorkspace(work_id)->color, "green");
  EXPECT_FALSE(service.RecolorWorkspace(work_id, "green"));
}

TEST_F(HeliumWorkspacesServiceTest, DeleteWorkspaceKeepsOne) {
  HeliumWorkspacesService service(nullptr, &prefs_);
  const std::string home_id = service.GetDefaultWorkspaceId();
  const std::string work_id = service.AddWorkspace();

  EXPECT_TRUE(service.DeleteWorkspace(work_id));
  EXPECT_EQ(service.workspaces().size(), 1u);
  EXPECT_EQ(service.GetDefaultWorkspaceId(), home_id);
  EXPECT_FALSE(service.DeleteWorkspace(home_id));
}

TEST_F(HeliumWorkspacesServiceTest, PersistsWorkspacesInPrefs) {
  std::string persisted_id;
  {
    HeliumWorkspacesService service(nullptr, &prefs_);
    persisted_id = service.AddWorkspace();
    service.RecolorWorkspace(persisted_id, "green");
  }

  HeliumWorkspacesService reloaded(nullptr, &prefs_);
  const Workspace* const workspace = reloaded.FindWorkspace(persisted_id);
  ASSERT_NE(workspace, nullptr);
  EXPECT_EQ(workspace->color, "green");
}

}  // namespace
}  // namespace helium_workspaces
