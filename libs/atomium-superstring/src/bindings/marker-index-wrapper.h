#ifndef SUPERSTRING_MARKER_INDEX_WRAPPER_H
#define SUPERSTRING_MARKER_INDEX_WRAPPER_H

#include <napi.h>
#include "marker-index.h"
#include "range.h"

class MarkerIndexWrapper : public Napi::ObjectWrap<MarkerIndexWrapper> {
public:
  static void init(Napi::Env env, Napi::Object exports);
  // Returns nullptr if the value is not a MarkerIndex.
  static MarkerIndex *from_js(Napi::Value);

  explicit MarkerIndexWrapper(const Napi::CallbackInfo &info);

private:
  static Napi::Value marker_ids_set_to_js(Napi::Env, const MarkerIndex::MarkerIdSet &);
  static Napi::Array marker_ids_vector_to_js(Napi::Env, const std::vector<MarkerIndex::MarkerId> &);

  void delete_(const Napi::CallbackInfo &info);
  Napi::Value generate_random_number(const Napi::CallbackInfo &info);
  void insert(const Napi::CallbackInfo &info);
  void set_exclusive(const Napi::CallbackInfo &info);
  void remove(const Napi::CallbackInfo &info);
  Napi::Value has(const Napi::CallbackInfo &info);
  Napi::Value splice(const Napi::CallbackInfo &info);
  Napi::Value get_start(const Napi::CallbackInfo &info);
  Napi::Value get_end(const Napi::CallbackInfo &info);
  Napi::Value get_range(const Napi::CallbackInfo &info);
  Napi::Value compare(const Napi::CallbackInfo &info);
  Napi::Value find_intersecting(const Napi::CallbackInfo &info);
  Napi::Value find_containing(const Napi::CallbackInfo &info);
  Napi::Value find_contained_in(const Napi::CallbackInfo &info);
  Napi::Value find_starting_in(const Napi::CallbackInfo &info);
  Napi::Value find_starting_at(const Napi::CallbackInfo &info);
  Napi::Value find_ending_in(const Napi::CallbackInfo &info);
  Napi::Value find_ending_at(const Napi::CallbackInfo &info);
  Napi::Value find_boundaries_after(const Napi::CallbackInfo &info);
  Napi::Value dump(const Napi::CallbackInfo &info);

  MarkerIndex marker_index;
};

#endif // SUPERSTRING_MARKER_INDEX_WRAPPER_H
