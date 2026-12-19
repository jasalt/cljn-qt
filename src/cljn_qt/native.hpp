#pragma once
#include "kernel.hpp"
#include <cpptrace/basic.hpp>
#include <jank/runtime/core/meta.hpp>
#include <jank/runtime/obj/exception_info.hpp>
#ifdef __GNUG__
#include <cxxabi.h>
#include <cstdlib>
#endif

namespace jqt::diagnostic
{
  // Only inspect a live registry entry on the GUI thread, never a pointer
  // captured before the failing call (the call may have deleted it).
  inline object_ref actual_class(object_ref id)
  {
    if(!on_gui_thread() || !conv::is_int(id)) return jank_nil;
    auto const it = objects().find(jank::runtime::to_int(id));
    if(it == objects().end() || !it->second) return jank_nil;
    return make_box(it->second->metaObject()->className());
  }

  inline object_ref exception_type(std::exception const &e)
  {
    auto const *name = typeid(e).name();
#ifdef __GNUG__
    int status{};
    std::unique_ptr<char, decltype(&std::free)> decoded{
      abi::__cxa_demangle(name, nullptr, nullptr, &status), &std::free };
    if(decoded) return make_box(decoded.get());
#endif
    return make_box(name);
  }

  inline object_ref location(jank::read::source const &source)
  {
    if(source == jank::read::source::unknown()) return jank_nil;
    return jank::runtime::get(jank::runtime::source_to_meta(source), conv::kw("jank/source"));
  }

  // Keep the original trace for lazy resolution by ex-map, not a trace
  // symbolized on the GUI thread. Preserve nested causes as ex-cause.
  inline object_ref runtime_exception(jank::error_ref const &e, object_ref data)
  {
    native_persistent_vector notes;
    for(auto const &note : e->notes)
      notes = notes.push_back(conv::map({ { "message", make_box(note.message) },
                                         { "kind", make_box(jank::error::note::kind_str(note.kind)) },
                                         { "source", location(note.source) } }));
    native_persistent_vector candidates;
    for(auto const &c : e->candidates)
      candidates = candidates.push_back(conv::map({ { "signature", make_box(c.signature) },
                                                   { "source", make_box(c.source) },
                                                   { "reason", make_box(c.reason) },
                                                   { "clang-reason", make_box(c.clang_reason) },
                                                   { "viable?", make_box(c.viable) } }));
    auto const details = conv::map({ { "kind", make_box(jank::error::kind_str(e->kind)) },
                                     { "source", location(e->source) },
                                     { "notes", make_box<persistent_vector>(notes) },
                                     { "candidates", make_box<persistent_vector>(candidates) } });
    auto const key = conv::kw("cljn-qt.native/debug");
    auto const debug = jank::runtime::get(data, key, conv::map({}));
    data = jank::runtime::assoc(data, key, jank::runtime::assoc(debug, conv::kw("runtime-error"), details));
    object_ref cause{ jank_nil };
    if(e->cause) cause = runtime_exception(e->cause.as_ref(), conv::map({}));
    auto const ex = jank::runtime::ex_info(e->message, data, cause);
    if(e->trace && !e->trace->frames.empty())
      ex->raw_trace = std::make_unique<cpptrace::raw_trace>(*e->trace);
    return ex;
  }
}

// Checked handle -> typed pointer accessors for ClojureNative's cpp/ interop.
// ClojureNative cannot spell qobject_cast<T *> (no template arguments, cpp/cast
// rejects downcasts), so each class gets a plain function jqt::as::T(id).
// Public Qt headers only.
#define JQT_AS(T)                                                            \
  namespace jqt::as                                                          \
  {                                                                          \
    inline ::T *T(::jank::runtime::object_ref id)                            \
    {                                                                        \
      if(!::jqt::conv::is_int(id))                                           \
        throw ::jqt::convert_error{ "cljn-qt: expected an object id" };       \
      return ::jank::runtime::convert<::T *>::from_object(id);                \
    }                                                                        \
  }

JQT_AS(QObject)
#define JQT_AS_BUILTIN(T) JQT_AS(T)
JQT_CLASSES(JQT_AS_BUILTIN)
#undef JQT_AS_BUILTIN
