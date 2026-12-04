// Copyright (c) 2013 GitHub Inc.
//
// Permission is hereby granted, free of charge, to any person obtaining
// a copy of this software and associated documentation files (the
// "Software"), to deal in the Software without restriction, including
// without limitation the rights to use, copy, modify, merge, publish,
// distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to
// the following conditions:
//
// The above copyright notice and this permission notice shall be
// included in all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
// MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
// NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
// LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
// OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
// WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

#include "repository.h"
#include <string.h>
#include <sys/stat.h>
#include <map>
#include <memory>
#include <utility>


namespace {

std::string ToStd(const Napi::Value& value) {
  return value.ToString().Utf8Value();
}

bool IsTruthyOption(const Napi::Value& options, const char* name) {
  if (!options.IsObject()) return false;
  return options.As<Napi::Object>().Get(name).ToBoolean().Value();
}

Napi::Value MakeNumber(Napi::Env env, double value) {
  return Napi::Number::New(env, value);
}

Napi::Error MakeError(Napi::Env env, const char* message) {
  return Napi::Error::New(env, message);
}

// Runs a Worker (Execute() on the thread pool, Finish(env) on the main thread)
// and calls `callback(error, result)`. Keeps the repository wrapper alive
// while the work is queued, since the worker uses its async_repository.
template <typename W>
class CallbackWorker : public Napi::AsyncWorker {
 public:
  template <typename... Args>
  CallbackWorker(Napi::Function callback, Napi::Object self, Args&&... args)
      : Napi::AsyncWorker(callback),
        self_(Napi::Persistent(self)),
        worker_(std::forward<Args>(args)...) {}

  void Execute() override {
    try {
      worker_.Execute();
    } catch (const std::exception& e) {
      SetError(e.what());
    }
  }

  void OnOK() override {
    Napi::HandleScope scope(Env());
    std::pair<Napi::Value, Napi::Value> result = worker_.Finish(Env());
    Callback().Call({result.first, result.second});
  }

 private:
  Napi::ObjectReference self_;
  W worker_;
};

}  // namespace

void Repository::Init(Napi::Env env, Napi::Object exports) {
  git_libgit2_init();

  const napi_property_attributes m = napi_default_method;
  Napi::Function ctor = DefineClass(env, "Repository", {
    InstanceMethod("getPath", &Repository::GetPath, m),
    InstanceMethod("_getWorkingDirectory", &Repository::GetWorkingDirectory, m),
    InstanceMethod("exists", &Repository::Exists, m),
    InstanceMethod("getSubmodulePaths", &Repository::GetSubmodulePaths, m),
    InstanceMethod("getHead", &Repository::GetHead, m),
    InstanceMethod("getHeadAsync", &Repository::GetHeadAsync, m),
    InstanceMethod("refreshIndex", &Repository::RefreshIndex, m),
    InstanceMethod("isIgnored", &Repository::IsIgnored, m),
    InstanceMethod("isSubmodule", &Repository::IsSubmodule, m),
    InstanceMethod("getConfigValue", &Repository::GetConfigValue, m),
    InstanceMethod("setConfigValue", &Repository::SetConfigValue, m),
    InstanceMethod("getStatus", &Repository::GetStatus, m),
    InstanceMethod("getStatusForPath", &Repository::GetStatusForPath, m),
    InstanceMethod("getStatusAsync", &Repository::GetStatusAsync, m),
    InstanceMethod("checkoutHead", &Repository::CheckoutHead, m),
    InstanceMethod("getReferenceTarget", &Repository::GetReferenceTarget, m),
    InstanceMethod("getDiffStats", &Repository::GetDiffStats, m),
    InstanceMethod("getIndexBlob", &Repository::GetIndexBlob, m),
    InstanceMethod("getHeadBlob", &Repository::GetHeadBlob, m),
    InstanceMethod("compareCommits", &Repository::CompareCommits, m),
    InstanceMethod("compareCommitsAsync", &Repository::CompareCommitsAsync, m),
    InstanceMethod("_release", &Repository::Release, m),
    InstanceMethod("getLineDiffs", &Repository::GetLineDiffs, m),
    InstanceMethod("getLineDiffDetails", &Repository::GetLineDiffDetails, m),
    InstanceMethod("getReferences", &Repository::GetReferences, m),
    InstanceMethod("checkoutRef", &Repository::CheckoutReference, m),
    InstanceMethod("add", &Repository::Add, m),
  });
  exports.Set("Repository", ctor);
}

static Napi::Object InitModule(Napi::Env env, Napi::Object exports) {
  Repository::Init(env, exports);
  return exports;
}

NODE_API_MODULE(git, InitModule)

Repository::Repository(const Napi::CallbackInfo& info)
    : Napi::ObjectWrap<Repository>(info) {
  int flags = 0;
  if (!info[1].ToBoolean().Value()) {
    flags |= GIT_REPOSITORY_OPEN_NO_SEARCH;
  }

  std::string repository_path = ToStd(info[0]);
  int result = git_repository_open_ext(
      &repository, repository_path.c_str(), flags, NULL);
  if (result != GIT_OK) {
    repository = NULL;
    async_repository = NULL;
    return;
  }

  result = git_repository_open_ext(
    &async_repository,
    git_repository_path(repository),
    GIT_REPOSITORY_OPEN_NO_SEARCH,
    NULL
  );
  if (result != GIT_OK) {
    // Do not leak the first handle (the original code did).
    git_repository_free(repository);
    repository = NULL;
    async_repository = NULL;
    return;
  }
}

Repository::~Repository() {
  if (repository != NULL) {
    git_repository_free(repository);
    repository = NULL;
  }
  if (async_repository != NULL) {
    git_repository_free(async_repository);
    async_repository = NULL;
  }
}

int Repository::GetBlob(const Napi::CallbackInfo& info,
                        git_repository* repo, git_blob*& blob) {
  std::string path = ToStd(info[0]);

  int useIndex = false;
  if (info.Length() >= 3) {
    if (IsTruthyOption(info[2], "useIndex"))
      useIndex = true;
  }

  if (useIndex) {
    git_index* index;
    if (git_repository_index(&index, repo) != GIT_OK)
      return -1;

    git_index_read(index, 0);
    const git_index_entry* entry = git_index_get_bypath(index, path.data(), 0);
    if (entry == NULL) {
      git_index_free(index);
      return -1;
    }

    const git_oid* blobSha = &entry->id;
    if (blobSha != NULL && git_blob_lookup(&blob, repo, blobSha) != GIT_OK)
      blob = NULL;
  } else {
    git_reference* head;
    if (git_repository_head(&head, repo) != GIT_OK)
      return -1;

    const git_oid* sha = git_reference_target(head);
    git_commit* commit;
    int commitStatus = git_commit_lookup(&commit, repo, sha);
    git_reference_free(head);
    if (commitStatus != GIT_OK)
      return -1;

    git_tree* tree;
    int treeStatus = git_commit_tree(&tree, commit);
    git_commit_free(commit);
    if (treeStatus != GIT_OK)
      return -1;

    git_tree_entry* treeEntry;
    if (git_tree_entry_bypath(&treeEntry, tree, path.c_str()) != GIT_OK) {
      git_tree_free(tree);
      return -1;
    }

    const git_oid* blobSha = git_tree_entry_id(treeEntry);
    if (blobSha != NULL && git_blob_lookup(&blob, repo, blobSha) != GIT_OK)
      blob = NULL;
    git_tree_entry_free(treeEntry);
    git_tree_free(tree);
  }

  if (blob == NULL)
    return -1;

  return 0;
}

// C++ equivalent to GIT_DIFF_OPTIONS_INIT, we can not use it directly because
// of C++'s strong typing.
git_diff_options Repository::CreateDefaultGitDiffOptions() {
  git_diff_options options = { 0 };
  options.version = GIT_DIFF_OPTIONS_VERSION;
  options.context_lines = 3;
  return options;
}

Napi::Value Repository::Exists(const Napi::CallbackInfo& info) {
  return Napi::Boolean::New(info.Env(), repository != NULL);
}

Napi::Value Repository::GetPath(const Napi::CallbackInfo& info) {
  const char* path = git_repository_path(repository);
  return Napi::String::New(info.Env(), path);
}

Napi::Value Repository::GetWorkingDirectory(const Napi::CallbackInfo& info) {
  const char* path = git_repository_workdir(repository);
  return Napi::String::New(info.Env(), path);
}

Napi::Value Repository::GetSubmodulePaths(const Napi::CallbackInfo& info) {
  std::vector<std::string> paths;
  git_submodule_foreach(repository, SubmoduleCallback, &paths);
  Napi::Array result = Napi::Array::New(info.Env(), paths.size());
  for (size_t i = 0; i < paths.size(); i++)
    result.Set(static_cast<uint32_t>(i),
               Napi::String::New(info.Env(), paths[i].data()));
  return result;
}

class HeadWorker {
  git_repository *repository;
  std::string result;

 public:
  void Execute() {
    git_reference *head;
    if (git_repository_head(&head, repository) != GIT_OK) return;

    if (git_repository_head_detached(repository) == 1) {
      const git_oid *oid = git_reference_target(head);
      if (oid) {
        result.resize(GIT_OID_HEXSZ);
        git_oid_tostr(&result[0], GIT_OID_HEXSZ + 1, oid);
      }
    } else {
      result = git_reference_name(head);
    }

    git_reference_free(head);
  }

  std::pair<Napi::Value, Napi::Value> Finish(Napi::Env env) {
    if (result.empty()) {
      return {env.Null(), env.Null()};
    } else {
      return {env.Null(), Napi::String::New(env, result)};
    }
  }

  explicit HeadWorker(git_repository *repository) : repository(repository) {}
};

Napi::Value Repository::GetHead(const Napi::CallbackInfo& info) {
  HeadWorker worker(repository);
  worker.Execute();
  return worker.Finish(info.Env()).second;
}

Napi::Value Repository::GetHeadAsync(const Napi::CallbackInfo& info) {
  auto* work = new CallbackWorker<HeadWorker>(
      info[0].As<Napi::Function>(), info.This().As<Napi::Object>(),
      async_repository);
  work->Queue();
  return info.Env().Undefined();
}

Napi::Value Repository::RefreshIndex(const Napi::CallbackInfo& info) {
  git_index* index;
  if (git_repository_index(&index, repository) == GIT_OK) {
    git_index_read(index, 0);
    git_index_free(index);
  }
  return info.Env().Undefined();
}

Napi::Value Repository::IsIgnored(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() < 1)
    return Napi::Boolean::New(env, false);

  std::string path = ToStd(info[0]);
  int ignored;
  if (git_ignore_path_is_ignored(&ignored, repository, path.c_str()) == GIT_OK)
    return Napi::Boolean::New(env, ignored == 1);
  else
    return Napi::Boolean::New(env, false);
}

Napi::Value Repository::IsSubmodule(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() < 1)
    return Napi::Boolean::New(env, false);

  git_index* index;
  if (git_repository_index(&index, repository) == GIT_OK) {
    std::string path = ToStd(info[0]);
    const git_index_entry* entry = git_index_get_bypath(index, path.c_str(), 0);
    bool isSubmodule =
        entry != NULL && (entry->mode & S_IFMT) == GIT_FILEMODE_COMMIT;
    git_index_free(index);
    return Napi::Boolean::New(env, isSubmodule);
  } else {
    return Napi::Boolean::New(env, false);
  }
}

Napi::Value Repository::GetConfigValue(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() < 1)
    return env.Null();

  git_config* config;
  if (git_repository_config_snapshot(&config, repository) != GIT_OK)
    return env.Null();

  std::string configKey = ToStd(info[0]);
  const char* configValue;
  if (git_config_get_string(&configValue, config, configKey.c_str()) == GIT_OK) {
    Napi::String result = Napi::String::New(env, configValue);
    git_config_free(config);
    return result;
  } else {
    git_config_free(config);
    return env.Null();
  }
}

Napi::Value Repository::SetConfigValue(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() != 2)
    return Napi::Boolean::New(env, false);

  git_config* config;
  if (git_repository_config(&config, repository) != GIT_OK)
    return Napi::Boolean::New(env, false);

  std::string configKey = ToStd(info[0]);
  std::string configValue = ToStd(info[1]);

  int errorCode = git_config_set_string(
      config, configKey.c_str(), configValue.c_str());
  git_config_free(config);
  return Napi::Boolean::New(env, errorCode == GIT_OK);
}

static int StatusCallback(const char* path, unsigned int status, void* payload) {
  auto statuses = static_cast<std::map<std::string, unsigned int> *>(payload);
  statuses->insert(std::make_pair(std::string(path), status));
  return GIT_OK;
}

class StatusWorker {
  git_repository *repository;
  std::map<std::string, unsigned int> statuses;
  bool has_paths = false;
  std::vector<std::string> paths;
  int code = GIT_OK;

 public:
  void Execute() {
    git_status_options options = GIT_STATUS_OPTIONS_INIT;
    options.flags = GIT_STATUS_OPT_INCLUDE_UNTRACKED | GIT_STATUS_OPT_RECURSE_UNTRACKED_DIRS;
    std::vector<char *> strings;
    if (has_paths) {
      for (auto& p : paths) strings.push_back(&p[0]);
      strings.push_back(NULL);
      options.pathspec.count = paths.size();
      options.pathspec.strings = strings.data();
    }
    code = git_status_foreach_ext(repository, &options, StatusCallback, &statuses);
  }

  std::pair<Napi::Value, Napi::Value> Finish(Napi::Env env) {
    if (code == GIT_OK) {
      Napi::Object result = Napi::Object::New(env);
      for (auto iter = statuses.begin(), end = statuses.end(); iter != end; ++iter) {
        result.Set(Napi::String::New(env, iter->first), MakeNumber(env, iter->second));
      }
      return {env.Null(), result};
    } else {
      return {MakeError(env, "Git status failed").Value(), env.Null()};
    }
  }

  StatusWorker(git_repository *repository, Napi::Value path_filter)
      : repository{repository} {
    if (path_filter.IsArray()) {
      Napi::Array js_paths = path_filter.As<Napi::Array>();
      has_paths = true;
      uint32_t count = js_paths.Length();
      for (uint32_t i = 0; i < count; i++) {
        paths.push_back(ToStd(js_paths.Get(i)));
      }
    }
  }
};

Napi::Value Repository::GetStatusAsync(const Napi::CallbackInfo& info) {
  Napi::Value path_filter = info.Length() > 1 ? info[1] : info.Env().Null();
  auto* work = new CallbackWorker<StatusWorker>(
      info[0].As<Napi::Function>(), info.This().As<Napi::Object>(),
      async_repository, path_filter);
  work->Queue();
  return info.Env().Undefined();
}

Napi::Value Repository::GetStatus(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  Napi::Value path_filter = info.Length() > 0 ? info[0] : env.Null();
  StatusWorker worker(repository, path_filter);
  worker.Execute();
  auto result = worker.Finish(env);
  if (result.first.IsNull()) {
    return result.second;
  } else {
    return Napi::Object::New(env);
  }
}

Napi::Value Repository::GetStatusForPath(const Napi::CallbackInfo& info) {
  std::string path = ToStd(info[0]);
  unsigned int status = 0;
  if (git_status_file(&status, repository, path.c_str()) == GIT_OK)
    return MakeNumber(info.Env(), status);
  else
    return MakeNumber(info.Env(), 0);
}

Napi::Value Repository::CheckoutHead(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() < 1)
    return Napi::Boolean::New(env, false);

  std::string utf8Path = ToStd(info[0]);
  char* path = &utf8Path[0];

  git_checkout_options options = GIT_CHECKOUT_OPTIONS_INIT;
  options.checkout_strategy = GIT_CHECKOUT_FORCE |
                              GIT_CHECKOUT_DISABLE_PATHSPEC_MATCH;
  git_strarray paths;
  paths.count = 1;
  paths.strings = &path;
  options.paths = paths;

  int result = git_checkout_head(repository, &options);
  return Napi::Boolean::New(env, result == GIT_OK);
}

Napi::Value Repository::GetReferenceTarget(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() < 1)
    return env.Null();

  std::string refName = ToStd(info[0]);
  git_oid sha;
  if (git_reference_name_to_id(&sha, repository, refName.c_str()) == GIT_OK) {
    char oid[GIT_OID_HEXSZ + 1];
    git_oid_tostr(oid, GIT_OID_HEXSZ + 1, &sha);
    return Napi::String::New(env, oid);
  } else {
    return env.Null();
  }
}

Napi::Value Repository::GetDiffStats(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();

  int added = 0;
  int deleted = 0;
  Napi::Object result = Napi::Object::New(env);
  result.Set("added", MakeNumber(env, added));
  result.Set("deleted", MakeNumber(env, deleted));

  if (info.Length() < 1)
    return result;

  git_reference* head;
  if (git_repository_head(&head, repository) != GIT_OK)
    return result;

  const git_oid* sha = git_reference_target(head);
  git_commit* commit;
  int commitStatus = git_commit_lookup(&commit, repository, sha);
  git_reference_free(head);
  if (commitStatus != GIT_OK)
    return result;

  git_tree* tree;
  int treeStatus = git_commit_tree(&tree, commit);
  git_commit_free(commit);
  if (treeStatus != GIT_OK)
    return result;

  std::string utf8Path = ToStd(info[0]);
  char* path = &utf8Path[0];

  git_diff_options options = CreateDefaultGitDiffOptions();
  git_strarray paths;
  paths.count = 1;
  paths.strings = &path;
  options.pathspec = paths;
  options.context_lines = 0;
  options.flags = GIT_DIFF_DISABLE_PATHSPEC_MATCH;

  git_diff* diffs;
  int diffStatus = git_diff_tree_to_workdir(&diffs, repository, tree, &options);
  git_tree_free(tree);
  if (diffStatus != GIT_OK)
    return result;

  int deltas = git_diff_num_deltas(diffs);
  if (deltas != 1) {
    git_diff_free(diffs);
    return result;
  }

  git_patch* patch;
  int patchStatus = git_patch_from_diff(&patch, diffs, 0);
  git_diff_free(diffs);
  if (patchStatus != GIT_OK)
    return result;

  int hunks = git_patch_num_hunks(patch);
  for (int i = 0; i < hunks; i++) {
    int lines = git_patch_num_lines_in_hunk(patch, i);
    for (int j = 0; j < lines; j++) {
      const git_diff_line* line;
      if (git_patch_get_line_in_hunk(&line, patch, i, j) == GIT_OK) {
        switch (line->origin) {
          case GIT_DIFF_LINE_ADDITION:
            added++;
            break;
          case GIT_DIFF_LINE_DELETION:
            deleted++;
            break;
        }
      }
    }
  }
  git_patch_free(patch);

  result.Set("added", MakeNumber(env, added));
  result.Set("deleted", MakeNumber(env, deleted));

  return result;
}

Napi::Value Repository::GetHeadBlob(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() < 1)
    return env.Null();

  std::string path = ToStd(info[0]);

  git_repository* repo = repository;
  git_reference* head;
  if (git_repository_head(&head, repo) != GIT_OK)
    return env.Null();

  const git_oid* sha = git_reference_target(head);
  git_commit* commit;
  int commitStatus = git_commit_lookup(&commit, repo, sha);
  git_reference_free(head);
  if (commitStatus != GIT_OK)
    return env.Null();

  git_tree* tree;
  int treeStatus = git_commit_tree(&tree, commit);
  git_commit_free(commit);
  if (treeStatus != GIT_OK)
    return env.Null();

  git_tree_entry* treeEntry;
  if (git_tree_entry_bypath(&treeEntry, tree, path.c_str()) != GIT_OK) {
    git_tree_free(tree);
    return env.Null();
  }

  git_blob* blob = NULL;
  const git_oid* blobSha = git_tree_entry_id(treeEntry);
  if (blobSha != NULL && git_blob_lookup(&blob, repo, blobSha) != GIT_OK)
    blob = NULL;
  git_tree_entry_free(treeEntry);
  git_tree_free(tree);
  if (blob == NULL)
    return env.Null();

  const char* content = static_cast<const char*>(git_blob_rawcontent(blob));
  Napi::String value = Napi::String::New(env, content);
  git_blob_free(blob);
  return value;
}

Napi::Value Repository::GetIndexBlob(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() < 1)
    return env.Null();

  std::string path = ToStd(info[0]);

  git_repository* repo = repository;
  git_index* index;
  if (git_repository_index(&index, repo) != GIT_OK)
    return env.Null();

  git_index_read(index, 0);
  const git_index_entry* entry = git_index_get_bypath(index, path.data(), 0);
  if (entry == NULL) {
    git_index_free(index);
    return env.Null();
  }

  git_blob* blob = NULL;
  const git_oid* blobSha = &entry->id;
  if (blobSha != NULL && git_blob_lookup(&blob, repo, blobSha) != GIT_OK)
    blob = NULL;
  git_index_free(index);
  if (blob == NULL)
    return env.Null();

  const char* content = static_cast<const char*>(git_blob_rawcontent(blob));
  Napi::String value = Napi::String::New(env, content);
  git_blob_free(blob);
  return value;
}

int Repository::SubmoduleCallback(
    git_submodule* submodule, const char* name, void* payload) {
  std::vector<std::string>* submodules =
      static_cast<std::vector<std::string>*>(payload);
  const char* submodulePath = git_submodule_path(submodule);
  if (submodulePath != NULL)
    submodules->push_back(submodulePath);
  return GIT_OK;
}

Napi::Value Repository::Release(const Napi::CallbackInfo& info) {
  if (repository != NULL) {
    git_repository_free(repository);
    repository = NULL;
  }
  return info.Env().Undefined();
}

unsigned GetCommitCount(git_repository *repository, git_oid *left_oid, git_oid *right_oid) {
  git_revwalk *revwalk;
  if (git_revwalk_new(&revwalk, repository) != GIT_OK) return 0;

  git_revwalk_push(revwalk, left_oid);
  git_revwalk_hide(revwalk, right_oid);

  unsigned result = 0;
  git_oid current_commit;
  while (git_revwalk_next(&current_commit, revwalk) == GIT_OK) result++;
  git_revwalk_free(revwalk);

  return result;
}

class CompareCommitsWorker {
  git_repository *repository;
  std::string left_id;
  std::string right_id;
  unsigned ahead_count = 0;
  unsigned behind_count = 0;

 public:
  void Execute() {
    git_oid left_oid;
    if (git_oid_fromstr(&left_oid, left_id.c_str()) != GIT_OK) return;

    git_oid right_oid;
    if (git_oid_fromstr(&right_oid, right_id.c_str()) != GIT_OK) return;

    git_oid merge_base;
    if (git_merge_base(&merge_base, repository, &left_oid, &right_oid) != GIT_OK) return;

    ahead_count = GetCommitCount(repository, &left_oid, &merge_base);
    behind_count = GetCommitCount(repository, &right_oid, &merge_base);
  }

  std::pair<Napi::Value, Napi::Value> Finish(Napi::Env env) {
    Napi::Object result = Napi::Object::New(env);
    result.Set("ahead", MakeNumber(env, ahead_count));
    result.Set("behind", MakeNumber(env, behind_count));
    return {env.Null(), result};
  }

  CompareCommitsWorker(git_repository *repository, Napi::Value js_left_id,
                       Napi::Value js_right_id) : repository(repository) {
    left_id = ToStd(js_left_id);
    right_id = ToStd(js_right_id);
  }
};

Napi::Value Repository::CompareCommits(const Napi::CallbackInfo& info) {
  if (info.Length() < 2)
    return info.Env().Null();

  CompareCommitsWorker worker(repository, info[0], info[1]);
  worker.Execute();
  return worker.Finish(info.Env()).second;
}

Napi::Value Repository::CompareCommitsAsync(const Napi::CallbackInfo& info) {
  if (info.Length() < 2)
    return info.Env().Null();

  auto* work = new CallbackWorker<CompareCommitsWorker>(
      info[0].As<Napi::Function>(), info.This().As<Napi::Object>(),
      async_repository, info[1], info[2]);
  work->Queue();
  return info.Env().Undefined();
}

int Repository::DiffHunkCallback(const git_diff_delta* delta,
                                 const git_diff_hunk* range,
                                 void* payload) {
  std::vector<git_diff_hunk>* ranges =
      static_cast<std::vector<git_diff_hunk>*>(payload);
  ranges->push_back(*range);
  return GIT_OK;
}

static void ApplyWhitespaceOptions(git_diff_options& options,
                                   const Napi::Value& optionsArg) {
  // Set GIT_DIFF_IGNORE_WHITESPACE when ignoreAllSpace: true
  if (IsTruthyOption(optionsArg, "ignoreAllSpace"))
    options.flags = GIT_DIFF_IGNORE_WHITESPACE;
  // Set GIT_DIFF_IGNORE_WHITESPACE_CHANGE when ignoreSpaceChange: true
  else if (IsTruthyOption(optionsArg, "ignoreSpaceChange"))
    options.flags = GIT_DIFF_IGNORE_WHITESPACE_CHANGE;
  // Set GIT_DIFF_IGNORE_WHITESPACE_EOL when ignoreSpaceAtEOL/ignoreEolWhitespace: true
  else if (IsTruthyOption(optionsArg, "ignoreSpaceAtEOL")
    || IsTruthyOption(optionsArg, "ignoreEolWhitespace"))
    options.flags = GIT_DIFF_IGNORE_WHITESPACE_EOL;
  // Set GIT_DIFF_NORMAL when none of the above are defined
  else
    options.flags = GIT_DIFF_NORMAL;
}

Napi::Value Repository::GetLineDiffs(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() < 2)
    return env.Null();

  std::string text = ToStd(info[1]);

  git_blob* blob = NULL;

  int getBlobResult = GetBlob(info, repository, blob);

  if (getBlobResult != 0)
    return env.Null();

  std::vector<git_diff_hunk> ranges;
  git_diff_options options = CreateDefaultGitDiffOptions();

  if (info.Length() >= 3)
    ApplyWhitespaceOptions(options, info[2]);

  options.context_lines = 0;
  if (git_diff_blob_to_buffer(blob, NULL, text.data(), text.length(), NULL,
                              &options, NULL, NULL, DiffHunkCallback, NULL,
                              &ranges) == GIT_OK) {
    Napi::Array result = Napi::Array::New(env, ranges.size());
    for (size_t i = 0; i < ranges.size(); i++) {
      Napi::Object range = Napi::Object::New(env);
      range.Set("oldStart", MakeNumber(env, ranges[i].old_start));
      range.Set("oldLines", MakeNumber(env, ranges[i].old_lines));
      range.Set("newStart", MakeNumber(env, ranges[i].new_start));
      range.Set("newLines", MakeNumber(env, ranges[i].new_lines));
      result.Set(static_cast<uint32_t>(i), range);
    }
    git_blob_free(blob);
    return result;
  } else {
    git_blob_free(blob);
    return env.Null();
  }
}

struct LineDiff {
  git_diff_hunk hunk;
  git_diff_line line;
};

int Repository::DiffLineCallback(const git_diff_delta* delta,
                                 const git_diff_hunk* range,
                                 const git_diff_line* line,
                                 void* payload) {
  LineDiff lineDiff;
  lineDiff.hunk = *range;
  lineDiff.line = *line;
  std::vector<LineDiff> * lineDiffs =
      static_cast<std::vector<LineDiff>*>(payload);
  lineDiffs->push_back(lineDiff);
  return GIT_OK;
}

Napi::Value Repository::GetLineDiffDetails(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() < 2)
    return env.Null();

  std::string text = ToStd(info[1]);

  git_blob* blob = NULL;

  int getBlobResult = GetBlob(info, repository, blob);

  if (getBlobResult != 0)
    return env.Null();

  std::vector<LineDiff> lineDiffs;
  git_diff_options options = CreateDefaultGitDiffOptions();

  if (info.Length() >= 3)
    ApplyWhitespaceOptions(options, info[2]);

  options.context_lines = 0;
  if (git_diff_blob_to_buffer(blob, NULL, text.data(), text.length(), NULL,
                              &options, NULL, NULL, NULL, DiffLineCallback,
                              &lineDiffs) == GIT_OK) {
    Napi::Array result = Napi::Array::New(env, lineDiffs.size());
    for (size_t i = 0; i < lineDiffs.size(); i++) {
      Napi::Object range = Napi::Object::New(env);
      range.Set("oldLineNumber", MakeNumber(env, lineDiffs[i].line.old_lineno));
      range.Set("newLineNumber", MakeNumber(env, lineDiffs[i].line.new_lineno));
      range.Set("oldStart", MakeNumber(env, lineDiffs[i].hunk.old_start));
      range.Set("newStart", MakeNumber(env, lineDiffs[i].hunk.new_start));
      range.Set("oldLines", MakeNumber(env, lineDiffs[i].hunk.old_lines));
      range.Set("newLines", MakeNumber(env, lineDiffs[i].hunk.new_lines));
      range.Set("line", Napi::String::New(env, lineDiffs[i].line.content,
                                          lineDiffs[i].line.content_len));
      result.Set(static_cast<uint32_t>(i), range);
    }
    git_blob_free(blob);
    return result;
  } else {
    git_blob_free(blob);
    return env.Null();
  }
}

Napi::Value Repository::ConvertStringVectorToArray(
    Napi::Env env, const std::vector<std::string>& vector) {
  size_t size = vector.size();
  Napi::Array array = Napi::Array::New(env, size);
  for (size_t i = 0; i < size; i++)
    array.Set(static_cast<uint32_t>(i), Napi::String::New(env, vector[i].c_str()));

  return array;
}

Napi::Value Repository::GetReferences(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  Napi::Object references = Napi::Object::New(env);
  std::vector<std::string> heads, remotes, tags;

  git_strarray strarray;
  git_reference_list(&strarray, repository);

  for (unsigned int i = 0; i < strarray.count; i++)
    if (strncmp(strarray.strings[i], "refs/heads/", 11) == 0)
      heads.push_back(strarray.strings[i]);
    else if (strncmp(strarray.strings[i], "refs/remotes/", 13) == 0)
      remotes.push_back(strarray.strings[i]);
    else if (strncmp(strarray.strings[i], "refs/tags/", 10) == 0)
      tags.push_back(strarray.strings[i]);

  git_strarray_free(&strarray);

  references.Set("heads", ConvertStringVectorToArray(env, heads));
  references.Set("remotes", ConvertStringVectorToArray(env, remotes));
  references.Set("tags", ConvertStringVectorToArray(env, tags));

  return references;
}

static int branch_checkout(git_repository* repo, const char* refName) {
  git_reference* ref = NULL;
  git_object* git_obj = NULL;
  git_checkout_options opts = GIT_CHECKOUT_OPTIONS_INIT;
  opts.checkout_strategy = GIT_CHECKOUT_SAFE;
  int success = -1;

  if (!(success = git_reference_lookup(&ref, repo, refName)) &&
      !(success = git_reference_peel(&git_obj, ref, GIT_OBJ_TREE)) &&
      !(success = git_checkout_tree(repo, git_obj, &opts)))
    success = git_repository_set_head(repo, refName);

  git_object_free(git_obj);
  git_obj = NULL;
  git_reference_free(ref);
  ref = NULL;

  return success;
}

Napi::Value Repository::CheckoutReference(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();

  if (info.Length() < 1)
    return Napi::Boolean::New(env, false);

  bool shouldCreateNewRef = info.Length() > 1 && info[1].ToBoolean().Value();

  std::string strRefName = ToStd(info[0]);
  const char* refName = strRefName.c_str();

  git_repository* repo = repository;

  if (branch_checkout(repo, refName) == GIT_OK) {
    return Napi::Boolean::New(env, true);
  } else if (shouldCreateNewRef) {
    // N.B.: git_branch_create needs a name like 'xxx', not 'refs/heads/xxx'
    if (strRefName.length() < 11)
      return Napi::Boolean::New(env, false);

    git_reference* head;
    if (git_repository_head(&head, repo) != GIT_OK)
      return Napi::Boolean::New(env, false);

    const git_oid* sha = git_reference_target(head);
    git_commit* commit;
    int commitStatus = git_commit_lookup(&commit, repo, sha);
    git_reference_free(head);

    if (commitStatus != GIT_OK)
      return Napi::Boolean::New(env, false);

    git_reference* branch;
    std::string shortRefName = strRefName.substr(11);

    int branchCreateStatus = git_branch_create(
        &branch, repo, shortRefName.c_str(), commit, 0);
    git_commit_free(commit);

    if (branchCreateStatus != GIT_OK)
      return Napi::Boolean::New(env, false);

    git_reference_free(branch);

    if (branch_checkout(repo, refName) == GIT_OK)
      return Napi::Boolean::New(env, true);
  }

  return Napi::Boolean::New(env, false);
}

static Napi::Error LastGitError(Napi::Env env, const char* fallback) {
  const git_error* e = giterr_last();
  return Napi::Error::New(env, e != NULL ? e->message : fallback);
}

Napi::Value Repository::Add(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();

  std::string path = ToStd(info[0]);

  git_index* index;
  if (git_repository_index(&index, repository) != GIT_OK)
    throw LastGitError(env, "Unknown error opening index");

  // Modify the in-memory index.
  if (git_index_add_bypath(index, path.c_str()) != GIT_OK) {
    git_index_free(index);
    throw LastGitError(env, "Unknown error adding path to index");
  }
  // Write this change in the index back to disk, so it is persistent
  if (git_index_write(index) != GIT_OK) {
    git_index_free(index);
    throw LastGitError(env, "Unknown error adding path to index");
  }
  git_index_free(index);
  return Napi::Boolean::New(env, true);
}
