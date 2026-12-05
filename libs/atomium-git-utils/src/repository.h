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

#ifndef SRC_REPOSITORY_H_
#define SRC_REPOSITORY_H_

#include <napi.h>

#include <string>
#include <vector>

#include "git2.h"

class Repository : public Napi::ObjectWrap<Repository> {
 public:
  static void Init(Napi::Env env, Napi::Object exports);
  explicit Repository(const Napi::CallbackInfo& info);
  ~Repository();

 private:
  Napi::Value GetPath(const Napi::CallbackInfo& info);
  Napi::Value GetWorkingDirectory(const Napi::CallbackInfo& info);
  Napi::Value GetSubmodulePaths(const Napi::CallbackInfo& info);
  Napi::Value Exists(const Napi::CallbackInfo& info);
  Napi::Value GetHead(const Napi::CallbackInfo& info);
  Napi::Value GetHeadAsync(const Napi::CallbackInfo& info);
  Napi::Value RefreshIndex(const Napi::CallbackInfo& info);
  Napi::Value IsIgnored(const Napi::CallbackInfo& info);
  Napi::Value IsSubmodule(const Napi::CallbackInfo& info);
  Napi::Value GetConfigValue(const Napi::CallbackInfo& info);
  Napi::Value SetConfigValue(const Napi::CallbackInfo& info);
  Napi::Value GetStatus(const Napi::CallbackInfo& info);
  Napi::Value GetStatusAsync(const Napi::CallbackInfo& info);
  Napi::Value GetStatusForPath(const Napi::CallbackInfo& info);
  Napi::Value CheckoutHead(const Napi::CallbackInfo& info);
  Napi::Value GetReferenceTarget(const Napi::CallbackInfo& info);
  Napi::Value GetDiffStats(const Napi::CallbackInfo& info);
  Napi::Value GetIndexBlob(const Napi::CallbackInfo& info);
  Napi::Value GetHeadBlob(const Napi::CallbackInfo& info);
  Napi::Value CompareCommits(const Napi::CallbackInfo& info);
  Napi::Value CompareCommitsAsync(const Napi::CallbackInfo& info);
  Napi::Value Release(const Napi::CallbackInfo& info);
  Napi::Value GetLineDiffs(const Napi::CallbackInfo& info);
  Napi::Value GetLineDiffDetails(const Napi::CallbackInfo& info);
  Napi::Value GetReferences(const Napi::CallbackInfo& info);
  Napi::Value CheckoutReference(const Napi::CallbackInfo& info);
  Napi::Value Add(const Napi::CallbackInfo& info);

  static int DiffHunkCallback(const git_diff_delta *delta,
                              const git_diff_hunk *hunk,
                              void *payload);
  static int DiffLineCallback(const git_diff_delta *delta,
                              const git_diff_hunk *hunk,
                              const git_diff_line *line,
                              void *payload);
  static int SubmoduleCallback(git_submodule *submodule, const char *name,
                               void *payload);

  static Napi::Value ConvertStringVectorToArray(
      Napi::Env env, const std::vector<std::string>& vector);

  static int GetBlob(const Napi::CallbackInfo& info,
                     git_repository* repo, git_blob*& blob);

  static git_diff_options CreateDefaultGitDiffOptions();

  git_repository* repository = NULL;
  git_repository* async_repository = NULL;
};

#endif  // SRC_REPOSITORY_H_
