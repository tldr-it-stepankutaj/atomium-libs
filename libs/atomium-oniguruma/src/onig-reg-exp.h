#ifndef SRC_ONIG_REG_EXP_H_
#define SRC_ONIG_REG_EXP_H_

#include <memory>
#include <mutex>
#include <string>

#include "onig-result.h"
#include "onig-string.h"

using ::std::shared_ptr;
using ::std::string;

class OnigRegExp {
 public:
  explicit OnigRegExp(const string& source);
  ~OnigRegExp();

  shared_ptr<OnigResult> Search(OnigString* str, int position);

 private:
  OnigRegExp(const OnigRegExp&);  // Disallow copying
  OnigRegExp &operator=(const OnigRegExp&);  // Disallow copying

  shared_ptr<OnigResult> Search(const char* data, size_t position, size_t end);

  std::mutex mutex_;  // guards the search cache (a scanner may be searched from several threads)
  string source_;
  regex_t* regex_;

  bool hasGAnchor;
  int lastSearchStrUniqueId;
  int lastSearchPosition;
  shared_ptr<OnigResult> lastSearchResult;
};

#endif  // SRC_ONIG_REG_EXP_H_
