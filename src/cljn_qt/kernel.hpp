#pragma once

/* cljn-qt's fixed Qt kernel. Adapted from glimmer-qt (MIT), see LICENSE.
 * Qt-owned callbacks contain only integer ids; ClojureNative values stay in ClojureNative atoms. */
#include <QApplication>
#include <QBoxLayout>
#include <QCalendarWidget>
#include <QCheckBox>
#include <QColor>
#include <QCloseEvent>
#include <QComboBox>
#include <QKeyEvent>
#include <QMetaEnum>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QCommandLinkButton>
#include <QDateTimeEdit>
#include <QDialog>
#include <QDial>
#include <QDoubleSpinBox>
#include <QFontComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QLayout>
#include <QSizePolicy>
#include <QGroupBox>
#include <QKeySequenceEdit>
#include <QLCDNumber>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMetaMethod>
#include <QModelIndex>
#include <QMetaProperty>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QTabBar>
#include <QTabWidget>
#include <QTextEdit>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <utility>
#include <array>
#include <exception>
#include <functional>
#include <iostream>
#include <limits>
#include <optional>
#include <unordered_map>
#include <vector>

#include "convert.hpp"
#include <jank/runtime/obj/promise.hpp>
#include <gc/gc.h>
#include <memory>
#include <new>

namespace jqt
{
  // A cell the GC scans but never collects, for a GC reference whose owner
  // lives in memory it doesn't scan. Freed with the last copy.
  template <typename T>
  std::shared_ptr<T> uncollectable(T value)
  {
    auto *p{ GC_malloc_uncollectable(sizeof(T)) };
    if(!p) throw std::bad_alloc{};
    return { new(p) T{ value }, [](T *cell) {
              cell->~T();
              GC_free(cell);
            } };
  }

  /* A ClojureNative value held only by Qt, inside a QVariant (experiment E2). The GC
   * doesn't scan Qt's heap, so the reference lives in an uncollectable cell:
   * the value stays reachable while any QVariant copy exists and becomes
   * collectable when the last copy goes away. */
  struct rooted_value
  {
    std::shared_ptr<jank::runtime::object_ref> c;

    rooted_value() = default;
    explicit rooted_value(jank::runtime::object_ref v)
      : c{ uncollectable(v) }
    {
    }
    jank::runtime::object_ref get() const
    {
      return c ? *c : jank::runtime::object_ref{ jank::runtime::jank_nil };
    }
    friend bool operator==(rooted_value const &a, rooted_value const &b)
    {
      return a.c == b.c || jank::runtime::equal(a.get(), b.get());
    }
  };
}
Q_DECLARE_METATYPE(jqt::rooted_value)

namespace jqt
{
  /* Wrapping row of widgets (CSS flex-wrap). Qt ships no flow layout, so this
   * is the classic Qt example layout, trimmed to the essentials. */
  class FlowLayout final : public QLayout
  {
  public:
    explicit FlowLayout(QWidget *parent, int spacing = -1) : QLayout{ parent }
    {
      setSpacing(spacing);
    }
    ~FlowLayout() override
    {
      while(auto *i{ takeAt(0) }) delete i;
    }
    void addItem(QLayoutItem *item) override { items.push_back({ item, 0 }); invalidate(); }
    void setStretchFactor(QWidget *widget, int stretch)
    {
      int const index{ indexOf(widget) };
      if(index < 0) return;
      items[index].stretch = std::max(0, stretch);
      invalidate();
    }
    void insertWidget(int index, QWidget *widget, int stretch)
    {
      addChildWidget(widget);
      items.insert(items.begin() + std::clamp(index, 0, count()), Item{ new QWidgetItem(widget), std::max(0, stretch) });
      invalidate();
    }
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int count() const override { return static_cast<int>(items.size()); }
    QLayoutItem *itemAt(int idx) const override
    {
      return 0 <= idx && static_cast<size_t>(idx) < items.size() ? items[idx].item : nullptr;
    }
    QLayoutItem *takeAt(int idx) override
    {
      if(idx < 0 || static_cast<size_t>(idx) >= items.size()) return nullptr;
      auto *it{ items[idx].item };
      items.erase(items.begin() + idx);
      invalidate();
      return it;
    }
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override
    {
      QSize s;
      for(auto const &entry : items)
        if(!entry.item->isEmpty()) s = s.expandedTo(entry.item->minimumSize());
      auto m{ contentsMargins() };
      s += QSize{ m.left() + m.right(), m.top() + m.bottom() };
      return s;
    }
    int heightForWidth(int width) const override { return doLayout(QRect{ 0, 0, width, 0 }, true); }
    void setGeometry(QRect const &rect) override
    {
      QLayout::setGeometry(rect);
      doLayout(rect, false);
    }
  private:
    int doLayout(QRect const &rect, bool testOnly) const
    {
      auto m{ contentsMargins() };
      auto effective{ rect.adjusted(m.left(), m.top(), -m.right(), -m.bottom()) };
      int y{ effective.y() }, lineHeight{ 0 }, used{ 0 }, first{ 0 };
      long long weight{ 0 };
      int const gap{ spacing() >= 0 ? spacing() :
                     (parentWidget() ? parentWidget()->style()->pixelMetric(QStyle::PM_LayoutHorizontalSpacing) : 0) };
      // Choose line breaks at preferred widths, then share only the spare space.
      auto placeLine = [&](int end) {
        if(testOnly) return;
        int x{ effective.x() }, extra{ std::max(0, effective.width() - used) };
        for(int j = first; j < end; ++j)
        {
          auto const [item, stretch] = items[j];
          if(item->isEmpty()) continue;
          auto size{ item->sizeHint().boundedTo(QSize{ effective.width(), lineHeight }) };
          int const share = weight ? static_cast<int>(1LL * extra * stretch / weight) : 0;
          size.rwidth() += share;
          item->setGeometry(QRect{ QPoint{ x, y }, size });
          x += size.width() + gap;
          extra -= share;
          weight -= stretch;
        }
      };
      for(int j = 0; j < count(); ++j)
      {
        auto const [item, stretch] = items[j];
        if(item->isEmpty()) continue;
        auto const hint{ item->sizeHint() };
        if(used && used + gap + hint.width() > effective.width())
        {
          placeLine(j);
          first = j;
          y += lineHeight + gap;
          used = lineHeight = 0;
          weight = 0;
        }
        used += (used ? gap : 0) + hint.width();
        weight += stretch;
        lineHeight = std::max(lineHeight, hint.height());
      }
      placeLine(count());
      return y + lineHeight - rect.y() + m.bottom();
    }
    struct Item { QLayoutItem *item; int stretch; };
    std::vector<Item> items;
  };
}

namespace jqt
{
  using jank::runtime::object_ref;
  using jank::runtime::make_box;
  using jank::runtime::jank_nil;
  using jank::runtime::obj::persistent_vector;
  using jank::runtime::detail::native_persistent_vector;

#define JQT_CLASSES(X)                                                           \
  X(QCalendarWidget) X(QCheckBox) X(QComboBox) X(QCommandLinkButton) X(QDateEdit) \
  X(QDateTimeEdit) X(QDial) X(QDoubleSpinBox) X(QFontComboBox) X(QFrame)        \
  X(QGroupBox) X(QKeySequenceEdit) X(QLCDNumber) X(QLabel) X(QLineEdit)         \
  X(QListView) X(QListWidget) X(QPlainTextEdit) X(QProgressBar) X(QPushButton)              \
  X(QRadioButton) X(QScrollArea) X(QScrollBar) X(QSlider) X(QSpinBox)          \
  X(QSplitter) X(QStackedWidget) X(QTabWidget) X(QTextEdit) X(QTimeEdit)       \
  X(QToolButton) X(QWidget) X(QMainWindow) X(QDialog) X(QMenu) X(QTimer)

  // Mirror ClojureNative's promise::deref until timed deref is available.
  inline object_ref await_promise(object_ref value, double timeout_ms, object_ref timeout)
  {
    using namespace std::chrono;
    auto const deadline = steady_clock::now() + duration<double, std::milli>{ timeout_ms };
    auto const p = jank::runtime::expect_object<jank::runtime::obj::promise>(value);
    auto state = p->state.wlock();
    bool const ready = p->sync.wait_until(state.as_lock(), deadline, [&] {
      return state->status == jank::runtime::obj::promise_status::ready;
    });
    return ready ? state->val : timeout;
  }

  inline int argc{ 1 };
  inline char arg0[]{ "cljn-qt" };
  inline char *argv[]{ arg0, nullptr };
  // Live objects by id. Constructed on first use: defqobject/moc registrations
  // run from dyld static initializers in other translation units, whose order
  // relative to this header's inline variables is unspecified and aborts with
  // __next_prime overflow on macOS (garbage map state; Linux ordered by luck).
  inline std::unordered_map<long long, QPointer<QObject>> &objects()
  {
    static std::unordered_map<long long, QPointer<QObject>> map;
    return map;
  }
  // Optional generated QObject classes, registered by cljn-qt.moc/defqobject.
  using object_factory = std::function<QObject *()>;
  inline std::unordered_map<std::string, object_factory> &custom_classes()
  {
    static std::unordered_map<std::string, object_factory> map;
    return map;
  }
  inline bool register_class(char const *name, object_factory factory)
  {
    custom_classes()[name] = factory;
    return true;
  }
  inline long long next_id{ 1 };

  /* A caught exception kept beyond its catch block. The GC doesn't scan C++
   * exception storage, so a thrown ClojureNative value or runtime error needs
   * a root of its own. Construct inside the catch block. */
  struct caught_error
  {
    std::exception_ptr thrown;
    std::shared_ptr<object_ref> value;
    std::shared_ptr<jank::error_ref> error;

    static caught_error current()
    {
      caught_error out;
      out.thrown = std::current_exception();
      try { throw; }
      catch(object_ref const &e) { out.value = uncollectable(e); }
      catch(jank::error_ref const &e) { out.error = uncollectable(e); }
      catch(...) {}
      return out;
    }
  };
  inline std::optional<caught_error> pending_exception;

  inline void ensure_app()
  {
    if(!qApp) new QApplication{ argc, argv };
  }
  inline int exec() { ensure_app(); return QApplication::exec(); }
  inline void quit() { if(qApp) QCoreApplication::quit(); }
  inline bool app_exists() { return qApp != nullptr; }
  inline bool on_gui_thread() { return qApp && QThread::currentThread() == qApp->thread(); }
  inline object_ref str(QString const &s) { return conv::string(s); }
  inline QString qstr(char const *s) { return QString::fromUtf8(s); }

  template <typename... Args>
  object_ref call_var(char const *name, Args const... args)
  {
    auto const v{ jank::runtime::__rt_ctx->find_var("cljn-qt.core", name) };
    if(!v.is_some()) throw std::runtime_error{ std::string{ "cljn-qt: no var " } + name };
    return v->deref().call(args...);
  }

  [[nodiscard]] inline bool report_error(object_ref value, char const *kind, std::string const &what,
                           char const *ctx, long long id, char const *phase)
  {
    try
    {
      return jank::runtime::truthy(call_var("callback-error!", value, make_box(kind),
                                           make_box(what.c_str()), make_box(ctx), make_box(id),
                                           make_box(phase)));
    }
    catch(...) { std::cerr << "cljn-qt: on-error threw: " << what << std::endl; }
    return false;
  }

  // Run a Qt-invoked callback; exceptions never unwind into Qt. phase is
  // "handler" (signal/event/slot handlers), "override" (virtual functions)
  // or "call" (jobs, cleanup); see the contracts ADR.
  template <typename F>
  void guard(F &&f, char const *ctx, long long id = 0, char const *phase = "handler")
  {
    try { f(); }
    catch(...)
    {
      auto const caught{ caught_error::current() };
      object_ref value{ jank_nil };
      char const *kind{ "unknown" };
      std::string what{ "unknown exception" };
      try { throw; }
      catch(object_ref const &e) { value = e; kind = "value"; what = jank::runtime::to_code_string(e); }
      catch(jank::error_ref const &e) { kind = "error"; what = e->message; }
      catch(convert_error const &e) { kind = "convert"; what = e.what(); }
      catch(std::exception const &e) { kind = "exception"; what = e.what(); }
      catch(...) {}
      if(report_error(value, kind, what, ctx, id, phase)) return;
      if(!pending_exception) pending_exception = caught;
      if(qApp) qApp->exit(1);
    }
  }

  // run!'s setup fn: unlike callbacks, a failure is never just reported.
  // Nothing useful is left running, so stop the loop and let run! rethrow,
  // whatever the :on-error mode.
  inline void run_setup(object_ref const f)
  {
    try { f.call(); }
    catch(...)
    {
      if(!pending_exception) pending_exception = caught_error::current();
      if(qApp) qApp->exit(1);
    }
  }

  inline void rethrow_pending()
  {
    // Still rooted while it is thrown; the caller's catch then holds it.
    auto const e{ std::exchange(pending_exception, std::nullopt) };
    if(e) std::rethrow_exception(e->thrown);
  }

  inline long long id_of(QObject *o)
  {
    auto v{ o->property("_jqt_id") };
    if(v.isValid()) return v.toLongLong();
    auto const id{ next_id++ };
    o->setProperty("_jqt_id", QVariant::fromValue<long long>(id));
    objects()[id] = o;
    QObject::connect(o, &QObject::destroyed, [id] {
      objects().erase(id);
      guard([id] { call_var("forget!", make_box(id)); }, "destroyed", 0, "call");
    });
    return id;
  }
  // {:row :column :model id}, or nil for an invalid index.
  inline object_ref model_index(QModelIndex const &i)
  {
    if(!i.isValid()) return jank_nil;
    return conv::map({ { "row", make_box(i.row()) }, { "column", make_box(i.column()) },
                       { "model", make_box(id_of(const_cast<QAbstractItemModel *>(i.model()))) } });
  }
  // The QApplication as an object id, so qt/get and qt/set! reach its properties
  // (quitOnLastWindowClosed, desktopFileName, applicationName, ...).
  inline long long app_id() { ensure_app(); return id_of(qApp); }
  inline QObject *object(long long id)
  {
    auto const it{ objects().find(id) };
    auto *o{ it == objects().end() ? nullptr : it->second.data() };
    if(!o) throw std::runtime_error{ "cljn-qt: dead or unknown object id " + std::to_string(id) };
    return o;
  }
  inline QWidget *widget(long long id)
  {
    auto *w{ qobject_cast<QWidget *>(object(id)) };
    if(!w) throw std::runtime_error{ "cljn-qt: object is not a widget" };
    return w;
  }
  // True for the classes the qt/ constructors create natively (JQT_CLASSES) and QObject.
  inline bool builtin_class(char const *name)
  {
#define JQT_IS(T) if(!std::strcmp(name, #T)) return true;
    JQT_CLASSES(JQT_IS)
#undef JQT_IS
    return !std::strcmp(name, "QObject");
  }
  inline int builtin_class_count()
  {
    int n{};
#define JQT_COUNT(T) ++n;
    JQT_CLASSES(JQT_COUNT)
#undef JQT_COUNT
    return n;
  }
  // A fresh parentless QWidget reports Qt::Window even when it is meant
  // to become an ordinary child. Specialized window types and explicitly
  // requested window types instead retain their flags when parented.
  inline bool owned_window(QWidget *w)
  {
    auto const type = w->windowType();
    return w->property("_jqt_owned_window").toBool() || qobject_cast<QMainWindow *>(w)
        || (type != Qt::Widget && type != Qt::Window);
  }
  inline bool is_owned_window(long long id)
  {
    auto *w = qobject_cast<QWidget *>(object(id));
    return w && owned_window(w);
  }
  inline long long make(char const *name, long long parent, int window_type = -1, bool stage = false)
  {
    ensure_app();
    auto *p{ parent ? object(parent) : nullptr };
    QObject *o{};
#define JQT_CREATE(T) if(!o && !std::strcmp(name, #T)) o = new T;
    JQT_CLASSES(JQT_CREATE)
#undef JQT_CREATE
    if(!o)
      if(auto it = custom_classes().find(name); it != custom_classes().end())
      {
        o = it->second();
        // Native wrappers without Q_OBJECT inherit their base metaObject's
        // className; retain the registered name for class-spec/make/on!.
        if(o) o->setProperty("_jqt_class", name);
      }
    if(!o) return 0;
    if(auto *w{ qobject_cast<QWidget *>(o) })
    {
      auto *pw{ qobject_cast<QWidget *>(p) };
      if(parent && !pw) { delete o; throw std::runtime_error{ "cljn-qt: widget parent is not a widget" }; }
      if(window_type >= 0)
      {
        w->setProperty("_jqt_owned_window", true);
        auto const flags = (w->windowFlags() & ~Qt::WindowType_Mask) | static_cast<Qt::WindowType>(window_type);
        w->setParent(pw, flags);
      }
      else if(parent && owned_window(w)) w->setParent(pw, w->windowFlags());
      else if(parent && !stage) w->setParent(pw);
    }
    else if(window_type >= 0)
    {
      delete o;
      throw std::runtime_error{ "cljn-qt: :window-type requires a QWidget" };
    }
    else if(parent) o->setParent(p);
    return id_of(o);
  }
  inline bool alive(long long id)
  {
    auto const it{ objects().find(id) };
    return it != objects().end() && !it->second.isNull();
  }
  inline object_ref class_name(long long id)
  {
    auto *o{ object(id) };
    auto const registered{ o->property("_jqt_class") };
    return registered.isValid() ? str(registered.toString()) : make_box(o->metaObject()->className());
  }
  inline long long parent(long long id) { auto *p{ object(id)->parent() }; return p ? id_of(p) : 0; }
  inline object_ref children(long long id)
  {
    native_persistent_vector v;
    for(auto *o : object(id)->children())
      if(o->property("_jqt_id").isValid() && o->objectName() != "_jqt_receiver")
        v = v.push_back(make_box(id_of(o)));
    return make_box<persistent_vector>(v);
  }
  inline long long find(long long id, object_ref name)
  {
    auto *o{ object(id)->findChild<QObject *>(conv::to_qstring(name), Qt::FindChildrenRecursively) };
    return o ? id_of(o) : 0;
  }
  inline void destroy(long long id) { object(id)->deleteLater(); }
  inline void show(long long id) { widget(id)->show(); }

  inline int prop_count(long long id) { return object(id)->metaObject()->propertyCount(); }
  inline object_ref prop_info(long long id, int i)
  {
    auto const p{ object(id)->metaObject()->property(i) };
    char const *kind{ "other" };
    if(p.isFlagType()) kind = "flags";
    else if(p.isEnumType()) kind = "enum";
    else switch(p.typeId())
    {
      case QMetaType::Bool: kind = "bool"; break;
      case QMetaType::Int: case QMetaType::UInt: case QMetaType::Short:
      case QMetaType::UShort: case QMetaType::LongLong: case QMetaType::ULongLong:
        kind = "int"; break;
      case QMetaType::Double: case QMetaType::Float: kind = "real"; break;
      case QMetaType::QString: kind = "string"; break;
      case QMetaType::QSize: case QMetaType::QSizeF: kind = "size"; break;
      case QMetaType::QPoint: case QMetaType::QPointF: kind = "point"; break;
      case QMetaType::QRect: case QMetaType::QRectF: kind = "rect"; break;
      case QMetaType::QStringList: kind = "list"; break;
      case QMetaType::QUrl: kind = "url"; break;
      case QMetaType::QColor: kind = "color"; break;
      case QMetaType::QDate: case QMetaType::QTime: case QMetaType::QDateTime: kind = "text"; break;
      case QMetaType::QVariant: kind = "variant"; break;
      case QMetaType::QVariantList: kind = "list"; break;
      case QMetaType::QVariantMap: kind = "map"; break;
      default:
        if(p.metaType().flags() & QMetaType::PointerToQObject) kind = "object";
        break;
    }
    return make_box<persistent_vector>(native_persistent_vector{
      make_box(p.name()), make_box(kind), make_box(p.isWritable())
    });
  }
  inline object_ref to_jank(QVariant const &v)
  {
    switch(v.typeId())
    {
      case QMetaType::Bool: return make_box(v.toBool());
      case QMetaType::Int: case QMetaType::UInt: case QMetaType::Short: case QMetaType::UShort:
      case QMetaType::Long: case QMetaType::LongLong:
        return make_box(v.toLongLong());
      case QMetaType::ULong: case QMetaType::ULongLong:
      {
        auto const n{ v.toULongLong() };
        if(std::in_range<long long>(n)) return make_box(static_cast<long long>(n));
        return make_box(jank::native_big_integer{ n });
      }
      case QMetaType::Double: case QMetaType::Float: return make_box(v.toDouble());
      case QMetaType::QString: return str(v.toString());
      case QMetaType::QModelIndex: return model_index(v.toModelIndex());
      case QMetaType::QSize: return conv::size(v.toSize());
      case QMetaType::QSizeF: return conv::size(v.toSizeF());
      case QMetaType::QPoint: return conv::point(v.toPoint());
      case QMetaType::QPointF: return conv::point(v.toPointF());
      case QMetaType::QRect: return conv::rect(v.toRect());
      case QMetaType::QRectF: return conv::rect(v.toRectF());
      case QMetaType::QColor: return conv::color(v.value<QColor>());
      case QMetaType::QUrl: return conv::url(v.toUrl());
      case QMetaType::QStringList: return conv::strings(v.toStringList());
      case QMetaType::QVariantList:
      {
        native_persistent_vector out;
        for(auto const &x : v.toList()) out = out.push_back(to_jank(x));
        return make_box<persistent_vector>(out);
      }
      case QMetaType::QVariantMap:
      {
        object_ref m{ jank::runtime::obj::persistent_hash_map::empty() };
        auto const map{ v.toMap() };
        for(auto it{ map.begin() }; it != map.end(); ++it)
          m = jank::runtime::assoc(m, str(it.key()), to_jank(it.value()));
        return m;
      }
      case QMetaType::QObjectStar:
      {
        auto *o{ v.value<QObject *>() };
        return o ? make_box(id_of(o)) : jank_nil;
      }
      case QMetaType::QVariant: return to_jank(v.value<QVariant>()); // nested variant
      case QMetaType::Nullptr: case QMetaType::UnknownType: return jank_nil;
      default:
        if(v.metaType() == QMetaType::fromType<rooted_value>()) return v.value<rooted_value>().get();
        if(v.metaType().flags() & QMetaType::PointerToQObject)
        {
          auto *o{ *static_cast<QObject *const *>(v.constData()) };
          return o ? make_box(id_of(o)) : jank_nil;
        }
        if(v.isNull() && !v.canConvert<QString>()) return jank_nil;
        return v.canConvert<QString>() ? str(v.toString()) : jank_nil;
    }
  }

  // Generic ClojureNative -> QVariant: nil, booleans, integers, reals, strings,
  // keywords (as names), vectors/lists/sets -> QVariantList,
  // maps -> QVariantMap (keys stringified; keywords without ':').
  // Anything else (functions, atoms, records, resources) is kept as the
  // ClojureNative value itself (rooted_value), opaque to Qt; to_jank returns it.
  inline QVariant to_variant(object_ref value, int depth = 0)
  {
    using namespace jank::runtime;
    if(depth > 64) throw std::runtime_error{ "cljn-qt: value nested too deeply" };
    if(value.is_nil()) return {};
    auto const key_name = [](object_ref k) {
      if(k.get_type() == object_type::keyword)
        return conv::from_text(to_string(k)).mid(1);
      return conv::from_text(to_string(k));
    };
    switch(value.get_type())
    {
      case object_type::boolean: return QVariant{ truthy(value) };
      case object_type::integer: case object_type::small_integer:
      {
        // int when it fits, as PySide does: Qt code that dispatches on the
        // variant's type (QVariantAnimation's interpolators, delegates,
        // QML) knows int but often not qlonglong.
        auto const n{ to_int(value) };
        if(n >= std::numeric_limits<int>::min() && n <= std::numeric_limits<int>::max())
          return QVariant{ static_cast<int>(n) };
        return QVariant::fromValue<long long>(n);
      }
      case object_type::real: case object_type::small_real: return QVariant{ value.to_real() };
      case object_type::persistent_string: return QVariant{ conv::to_qstring(value) };
      case object_type::keyword: return QVariant{ key_name(value) };
      default: break;
    }
    if(is_map(value))
    {
      QVariantMap m;
      for(auto it{ seq(value) }; it.is_some(); it = next(it))
      {
        auto const e{ first(it) };
        m.insert(key_name(nth(e, make_box(0))), to_variant(nth(e, make_box(1)), depth + 1));
      }
      return m;
    }
    if(is_sequential(value) || is_set(value))
    {
      QVariantList l;
      for(auto it{ seq(value) }; it.is_some(); it = next(it)) l.push_back(to_variant(first(it), depth + 1));
      return l;
    }
    return QVariant::fromValue(rooted_value{ value });
  }

  // A type's name for messages. Qt has none for an invalid type, which is what
  // moc records for a parameter whose class is only declared.
  inline char const *type_name(QMetaType type)
  {
    auto const *name{ type.name() };
    return name ? name : "(incomplete or unregistered type)";
  }

  // A QVariant whose metaType() is exactly `type`. For type QVariant the
  // result wraps the converted value, so constData() points at a QVariant.
  inline QVariant typed_variant(object_ref value, QMetaType type)
  {
    using namespace jank::runtime;
    auto const bad = [&] {
      return std::runtime_error{ std::string{ "cljn-qt: invalid value for " } + type_name(type) + ": "
                                 + to_code_string(value).c_str() };
    };
    switch(type.id())
    {
      case QMetaType::Bool:
        if(value.get_type() == object_type::boolean) return QVariant{ truthy(value) };
        throw bad();
      case QMetaType::Int:
        if(value.get_type() == object_type::integer || value.get_type() == object_type::small_integer)
        {
          auto const n{ to_int(value) };
          if(n >= std::numeric_limits<int>::min() && n <= std::numeric_limits<int>::max())
            return QVariant{ static_cast<int>(n) };
        }
        throw bad();
      case QMetaType::Double:
        if(is_number(value)) return QVariant{ value.to_real() };
        throw bad();
      case QMetaType::QString:
        if(value.get_type() == object_type::persistent_string) return QVariant{ conv::to_qstring(value) };
        throw bad();
      case QMetaType::QVariant:
      {
        auto const inner{ to_variant(value) };
        return QVariant{ type, &inner };
      }
      case QMetaType::QVariantList:
        if(!value.is_nil() && !is_map(value) && (is_sequential(value) || is_set(value)))
          return QVariant{ to_variant(value).toList() };
        throw bad();
      case QMetaType::QVariantMap:
        if(is_map(value)) return QVariant{ to_variant(value).toMap() };
        throw bad();
      default: break;
    }
    if(type.flags() & QMetaType::PointerToQObject)
    {
      QObject *o{};
      if(value.get_type() == object_type::integer || value.get_type() == object_type::small_integer)
        o = object(to_int(value));
      else if(!value.is_nil()) throw bad();
      if(o && type.metaObject() && !o->metaObject()->inherits(type.metaObject())) throw bad();
      return QVariant{ type, &o };
    }
    throw std::runtime_error{ std::string{ "cljn-qt: unsupported Qt type " } + type_name(type) };
  }

  inline object_ref read(long long id, int index)
  {
    auto *o{ object(id) };
    auto const p{ o->metaObject()->property(index) };
    auto const v{ p.read(o) };
    if(p.isEnumType())
    {
      auto const e{ p.enumerator() };
      return make_box((e.isFlag() ? e.valueToKeys(v.toInt()) : QByteArray{ e.valueToKey(v.toInt()) }).constData());
    }
    return to_jank(v);
  }
  [[nodiscard]] inline bool write_prop(QObject *o, QMetaProperty const &prop, QVariant const &v, bool quiet)
  {
    // An equal value is not written: setters such as QLineEdit::setText reset
    // the cursor and undo history even when nothing changes, which breaks
    // controlled inputs that write typed text back.
    if(prop.isReadable() && prop.read(o) == v) return true;
    std::optional<QSignalBlocker> blocker;
    if(quiet) blocker.emplace(o);
    return prop.write(o, v);
  }
  [[nodiscard]] inline bool write_prop(long long id, int index, QVariant const &v, bool quiet)
  {
    auto *o{ object(id) };
    return write_prop(o, o->metaObject()->property(index), v, quiet);
  }
  // Convert and write against the same property, including QStringList.
  [[nodiscard]] inline bool write_value(long long id, int index, object_ref value, bool quiet)
  {
    auto *o{ object(id) };
    auto const prop{ o->metaObject()->property(index) };
    QVariant v;
    try
    {
      switch(prop.typeId())
      {
        case QMetaType::QSize: v = conv::to_qsize(value); break;
        case QMetaType::QSizeF: v = conv::to_qsizef(value); break;
        case QMetaType::QPoint: v = conv::to_qpoint(value); break;
        case QMetaType::QPointF: v = conv::to_qpointf(value); break;
        case QMetaType::QRect: v = conv::to_qrect(value); break;
        case QMetaType::QRectF: v = conv::to_qrectf(value); break;
        case QMetaType::QStringList: v = conv::to_qstringlist(value); break;
        case QMetaType::QUrl: v = conv::to_qurl(value); break;
        case QMetaType::QVariant: v = to_variant(value); break;
        default: v = typed_variant(value, prop.metaType()); break;
      }
    }
    catch(convert_error const &) { return false; }
    return write_prop(o, prop, v, quiet);
  }
  [[nodiscard]] inline bool write_bool(long long id, int p, bool v, bool q) { return write_prop(id, p, v, q); }
  [[nodiscard]] inline bool write_real(long long id, int p, double v, bool q) { return write_prop(id, p, v, q); }
  // QVariant's integer conversions wrap silently, so check the range first.
  inline bool int_fits(QMetaType type, long long v)
  {
    switch(type.id())
    {
      case QMetaType::Int: return std::in_range<int>(v);
      case QMetaType::UInt: return std::in_range<unsigned>(v);
      case QMetaType::Short: return std::in_range<short>(v);
      case QMetaType::UShort: return std::in_range<unsigned short>(v);
      case QMetaType::ULongLong: return v >= 0;
      default: return true;
    }
  }
  [[nodiscard]] inline bool write_int(long long id, int p, long long v, bool q)
  {
    auto *o{ object(id) };
    auto const prop{ o->metaObject()->property(p) };
    return int_fits(prop.metaType(), v) && write_prop(o, prop, QVariant::fromValue(v), q);
  }
  [[nodiscard]] inline bool write_str(long long id, int p, object_ref v, bool q) { return write_prop(id, p, conv::to_qstring(v), q); }
  [[nodiscard]] inline bool write_color(long long id, int p, object_ref v, bool q)
  {
    try { return write_prop(id, p, conv::to_qcolor(v), q); }
    catch(convert_error const &) { return false; }
  }
  [[nodiscard]] inline bool reset(long long id, int index, bool quiet)
  {
    auto *o{ object(id) }; auto const prop{ o->metaObject()->property(index) };
    if(!prop.isResettable()) return false;
    std::optional<QSignalBlocker> blocker; if(quiet) blocker.emplace(o);
    return prop.reset(o);
  }

  inline int method_count(long long id) { return object(id)->metaObject()->methodCount(); }
  inline object_ref signal_info(long long id, int i)
  {
    auto const m{ object(id)->metaObject()->method(i) };
    if(m.methodType() != QMetaMethod::Signal) return jank_nil;
    native_persistent_vector params;
    for(auto const &p : m.parameterTypes()) params = params.push_back(make_box(p.constData()));
    return make_box<persistent_vector>(native_persistent_vector{ make_box(m.name().constData()), make_box(m.methodSignature().constData()), make_box<persistent_vector>(params) });
  }

  // Item lists of QComboBox and QListWidget (qt/items, qt/set-items!).
  inline object_ref items(long long id)
  {
    auto *o{ object(id) };
    QStringList out;
    if(auto *c{ qobject_cast<QComboBox *>(o) })
      for(int i{}; i < c->count(); ++i) out.push_back(c->itemText(i));
    else if(auto *l{ qobject_cast<QListWidget *>(o) })
      for(int i{}; i < l->count(); ++i) out.push_back(l->item(i)->text());
    else throw convert_error{ std::string{ "cljn-qt: items needs a QComboBox or QListWidget, not " } + o->metaObject()->className() };
    return conv::strings(out);
  }
  struct item_widget
  {
    QComboBox *combo;
    QListWidget *list;

    explicit item_widget(QObject *o) : combo(qobject_cast<QComboBox *>(o)), list(qobject_cast<QListWidget *>(o))
    {
      if(!combo && !list)
        throw convert_error{ std::string{ "cljn-qt: items needs a QComboBox or QListWidget, not " } + o->metaObject()->className() };
    }
    int count() const { return combo ? combo->count() : list->count(); }
    int current() const { return combo ? combo->currentIndex() : list->currentRow(); }
    QString text(int i) const { return combo ? combo->itemText(i) : list->item(i)->text(); }
    QMap<int, QVariant> roles(int i) const
    {
      auto data = combo ? combo->model()->itemData(combo->model()->index(i, combo->modelColumn(), combo->rootModelIndex()))
                        : list->model()->itemData(list->model()->index(i, 0));
      data.remove(Qt::DisplayRole);
      data.remove(Qt::EditRole);
      return data;
    }
    QVariant data(int i, int role) const
    {
      if(i < 0 || i >= count()) return {};
      return combo ? combo->itemData(i, role) : list->item(i)->data(role);
    }
  };

  inline int item_role(object_ref role)
  {
    if(conv::is_int(role))
    {
      auto const n = jank::runtime::to_int(role);
      if(n < 0 || n > std::numeric_limits<int>::max()) conv::fail("a non-negative Qt item role", role);
      return static_cast<int>(n);
    }
    auto const e = QMetaEnum::fromType<Qt::ItemDataRole>();
    if(role.get_type() == jank::runtime::object_type::keyword)
    {
      // Qt's role names end in Role. Allow both :tool-tip and :tool-tip-role.
      auto const name = conv::pascal_case(conv::plain_text(role));
      bool ok{};
      auto const n = e.keyToValue((name + "Role").c_str(), &ok);
      if(ok) return n;
    }
    return conv::enum_value(e, role);
  }
  inline bool is_list_widget(long long id) { return qobject_cast<QListWidget *>(object(id)); }
  inline object_ref item_data(long long id, long long index, object_ref role)
  {
    item_widget const w{ object(id) };
    auto const r = item_role(role);
    return index >= 0 && index < w.count() ? to_jank(w.data(static_cast<int>(index), r)) : jank_nil;
  }
  inline object_ref current_data(long long id, object_ref role)
  {
    item_widget const w{ object(id) };
    return to_jank(w.data(w.current(), item_role(role)));
  }
  // Use ClojureNative equality, not QVariant's coercing comparison.
  inline int find_item_value(long long id, object_ref value)
  {
    item_widget const w{ object(id) };
    if(!value.is_nil())
      for(int i = 0; i < w.count(); ++i)
        if(jank::runtime::equal(value, to_jank(w.data(i, Qt::UserRole)))) return i;
    return -1;
  }

  struct item_spec
  {
    QString text;
    QMap<int, QVariant> roles;
  };
  inline item_spec read_item(object_ref item)
  {
    using namespace jank::runtime;
    if(!is_map(item)) return { conv::to_qstring(item), {} };
    item_spec out{ conv::to_qstring(get(item, conv::kw("text"))), {} };
    auto const value = get(item, conv::kw("value"));
    if(!value.is_nil()) out.roles.insert(Qt::UserRole, QVariant::fromValue(rooted_value{ value }));
    auto const roles = get(item, conv::kw("roles"));
    if(roles.is_nil()) return out;
    conv::require_map(roles, "a map of Qt item roles");
    for(auto it = seq(roles); it.is_some(); it = next(it))
    {
      auto const e = first(it);
      auto const role = item_role(nth(e, make_box(0)));
      if(role == Qt::DisplayRole || role == Qt::EditRole || role == Qt::UserRole)
        throw convert_error{ "cljn-qt: use :text for display/edit roles and :value for Qt::UserRole" };
      auto const data = to_variant(nth(e, make_box(1)));
      if(data.isValid()) out.roles.insert(role, data);
    }
    return out;
  }

  inline bool set_items(long long id, object_ref value)
  {
    using namespace jank::runtime;
    auto *o = object(id);
    item_widget const w{ o };
    if(value.is_nil() || is_map(value) || !is_sequential(value)) conv::fail("a sequence of strings or item descriptors", value);
    std::vector<item_spec> specs;
    for(auto it = seq(value); it.is_some(); it = next(it)) specs.push_back(read_item(first(it)));
    int const count = static_cast<int>(specs.size());
    bool same = w.count() == count;
    for(int i = 0; same && i < count; ++i)
      same = w.text(i) == specs[i].text && w.roles(i) == specs[i].roles;
    if(same) return false;

    int const old = w.current();
    int selected = std::min(old, count - 1);
    auto const old_value = to_jank(w.data(old, Qt::UserRole));
    if(old >= 0)
    {
      auto const label = w.combo ? w.combo->currentText() : w.text(old);
      for(int i = 0; i < count; ++i)
      {
        bool const match = old_value.is_nil()
          ? specs[i].text == label
          : equal(old_value, to_jank(specs[i].roles.value(Qt::UserRole)));
        if(match) { selected = i; break; }
      }
    }
    QSignalBlocker const blocker{ o };
    if(w.combo)
    {
      w.combo->clear();
      for(auto const &s : specs)
      {
        int const i = w.combo->count();
        w.combo->addItem(s.text);
        for(auto it = s.roles.cbegin(); it != s.roles.cend(); ++it) w.combo->setItemData(i, it.value(), it.key());
      }
      w.combo->setCurrentIndex(count ? std::max(selected, 0) : -1);
    }
    else
    {
      QSignalBlocker const selection{ w.list->selectionModel() };
      w.list->clear();
      // Set data before insertion (a sorted list can move items on insertion).
      QListWidgetItem *selected_item{};
      for(int i = 0; i < count; ++i)
      {
        auto const &s = specs[i];
        auto *item = new QListWidgetItem(s.text);
        for(auto it = s.roles.cbegin(); it != s.roles.cend(); ++it) item->setData(it.key(), it.value());
        w.list->addItem(item);
        if(i == selected) selected_item = item;
      }
      if(selected_item) w.list->setCurrentItem(selected_item);
      else w.list->setCurrentRow(-1);
    }
    return true;
  }
  inline bool block_signals(long long id, bool block) { return object(id)->blockSignals(block); }

  // Public slots and Q_INVOKABLE methods, for qt/invoke!: [name signature [param types]], or nil.
  inline object_ref method_info(long long id, int i)
  {
    auto const m{ object(id)->metaObject()->method(i) };
    if(m.access() != QMetaMethod::Public
       || (m.methodType() != QMetaMethod::Slot && m.methodType() != QMetaMethod::Method))
      return jank_nil;
    native_persistent_vector params;
    for(auto const &p : m.parameterTypes()) params = params.push_back(make_box(p.constData()));
    return make_box<persistent_vector>(native_persistent_vector{ make_box(m.name().constData()), make_box(m.methodSignature().constData()), make_box<persistent_vector>(params) });
  }
  inline object_ref normalized_signature(object_ref signature)
  {
    return make_box(QMetaObject::normalizedSignature(conv::plain_text(signature).c_str()).constData());
  }

  // The QMetaEnum of a registered (Q_ENUM / Q_ENUM_NS) enum type, or invalid.
  inline QMetaEnum meta_enum(QMetaType type)
  {
    auto const *mo{ type.metaObject() };
    if(!mo || !(type.flags() & QMetaType::IsEnumeration)) return {};
    // "Qt::FocusPolicy", or "QFlags<Qt::AlignmentFlag>" for flags;
    // indexOfEnumerator also matches a flag's enum name.
    QByteArray name{ type.name() };
    if(name.startsWith("QFlags<") && name.endsWith('>')) name = name.mid(7, name.size() - 8);
    auto const at{ name.lastIndexOf("::") };
    if(at >= 0) name = name.mid(at + 2);
    auto const i{ mo->indexOfEnumerator(name.constData()) };
    return i < 0 ? QMetaEnum{} : mo->enumerator(i);
  }

  inline long long read_enum(QMetaType type, void const *data)
  {
    switch(type.sizeOf())
    {
      case 1: return *static_cast<qint8 const *>(data);
      case 2: return *static_cast<qint16 const *>(data);
      case 8: return *static_cast<qint64 const *>(data);
      default: return *static_cast<qint32 const *>(data);
    }
  }

  // A method argument of exactly `type`: the property conversions, plus
  // registered enums from keywords. Throws on a value the type can't take.
  inline QVariant method_argument(object_ref value, QMetaType type)
  {
    using namespace jank::runtime;
    switch(type.id())
    {
      case QMetaType::QSize: return conv::to_qsize(value);
      case QMetaType::QSizeF: return conv::to_qsizef(value);
      case QMetaType::QPoint: return conv::to_qpoint(value);
      case QMetaType::QPointF: return conv::to_qpointf(value);
      case QMetaType::QRect: return conv::to_qrect(value);
      case QMetaType::QRectF: return conv::to_qrectf(value);
      case QMetaType::QStringList: return conv::to_qstringlist(value);
      case QMetaType::QUrl: return conv::to_qurl(value);
      case QMetaType::QColor: return conv::to_qcolor(value);
      case QMetaType::LongLong:
        if(conv::is_int(value)) return QVariant::fromValue<qlonglong>(to_int(value));
        break;
      case QMetaType::Float:
        if(is_number(value)) return QVariant{ static_cast<float>(value.to_real()) };
        break;
      case QMetaType::QModelIndex:
      {
        // {:row :column :model id} as qt/get returns it; nil is the root index.
        if(value.is_nil()) return QVariant::fromValue(QModelIndex{});
        conv::require_map(value, "QModelIndex");
        auto *m{ qobject_cast<QAbstractItemModel *>(object(conv::integer(value, "model", "QModelIndex"))) };
        if(!m) throw convert_error{ "cljn-qt: QModelIndex :model is not an item model" };
        auto const i{ m->index(conv::integer(value, "row", "QModelIndex"), conv::integer(value, "column", "QModelIndex")) };
        if(!i.isValid()) throw convert_error{ "cljn-qt: QModelIndex out of range: " + std::string{ to_code_string(value).c_str() } };
        return QVariant::fromValue(i);
      }
      default: break;
    }
    if(auto const e{ meta_enum(type) }; e.isValid())
    {
      auto const n{ e.isFlag() ? conv::flags_value(e, value) : conv::enum_value(e, value) };
      // An integer passed for a narrow enum must fit its 8 or 16 bits.
      if((type.sizeOf() == 1 && !std::in_range<qint8>(n) && !std::in_range<quint8>(n))
         || (type.sizeOf() == 2 && !std::in_range<qint16>(n) && !std::in_range<quint16>(n)))
        conv::fail(type_name(type), value);
      QVariant v{ type };
      switch(type.sizeOf())
      {
        case 1: *static_cast<qint8 *>(v.data()) = static_cast<qint8>(n); break;
        case 2: *static_cast<qint16 *>(v.data()) = static_cast<qint16>(n); break;
        case 8: *static_cast<qint64 *>(v.data()) = n; break;
        default: *static_cast<qint32 *>(v.data()) = n; break;
      }
      return v;
    }
    return typed_variant(value, type);
  }

  // Invoke the first of the methods at `indices` (in order) whose parameters
  // accept `args`, directly on the calling (GUI) thread. Returns the converted
  // result, nil for void. Throws convert_error when no candidate accepts args.
  inline object_ref invoke_method(long long id, object_ref indices, object_ref args)
  {
    using namespace jank::runtime;
    auto *o{ object(id) };
    auto const *mo{ o->metaObject() };
    auto const values{ try_object<persistent_vector>(args) };
    auto const count{ static_cast<int>(values->count()) };
    if(count > 10) throw convert_error{ "cljn-qt: invoke! takes at most 10 arguments" };
    std::string rejected;
    for(auto it{ seq(indices) }; it.is_some(); it = next(it))
    {
      auto const m{ mo->method(static_cast<int>(to_int(first(it)))) };
      if(m.parameterCount() != count) continue;
      std::array<QVariant, 10> storage;
      try
      {
        for(int i{}; i < count; ++i) storage[i] = method_argument(values->data[i], m.parameterMetaType(i));
      }
      catch(std::exception const &e)
      {
        rejected += std::string{ rejected.empty() ? "" : "; " } + m.methodSignature().constData() + ": " + e.what();
        continue;
      }
      std::array<QGenericArgument, 10> call;
      auto const types{ m.parameterTypes() };
      for(int i{}; i < count; ++i) call[i] = QGenericArgument{ types[i].constData(), storage[i].constData() };
      auto const rt{ m.returnMetaType() };
      auto const has_result{ rt.isValid() && rt.id() != QMetaType::Void };
      QVariant result{ has_result ? QVariant{ rt } : QVariant{} };
      QGenericReturnArgument ret{};
      if(has_result) ret = QGenericReturnArgument{ m.typeName(), result.data() };
      if(!m.invoke(o, Qt::DirectConnection, ret, call[0], call[1], call[2], call[3], call[4],
                   call[5], call[6], call[7], call[8], call[9]))
        throw std::runtime_error{ std::string{ "cljn-qt: Qt could not invoke " } + m.methodSignature().constData() };
      if(!has_result) return jank_nil;
      // Registered enums as keywords, as qt/get reads enum properties. Kept
      // out of to_jank so signal arguments keep their existing shape.
      if(auto const e{ meta_enum(rt) }; e.isValid())
      {
        auto const n{ static_cast<int>(read_enum(rt, result.constData())) };
        return e.isFlag() ? conv::flags_keys(e, n) : conv::enum_key(e, n);
      }
      return to_jank(result);
    }
    throw convert_error{ "cljn-qt: no overload accepts these arguments: " + rejected };
  }

  class receiver final : public QObject
  {
  public:
    receiver(QObject *owner, long long id) : QObject(owner), id(id)
    { setObjectName("_jqt_receiver"); }
    bool add(QMetaMethod m)
    {
      for(auto const &w : wired) if(w.methodIndex() == m.methodIndex()) return true;
      auto slot{ QObject::staticMetaObject.methodCount() + static_cast<int>(wired.size()) };
      if(!QMetaObject::connect(parent(), m.methodIndex(), this, slot, Qt::DirectConnection)) return false;
      wired.push_back(m);
      return true;
    }
    int qt_metacall(QMetaObject::Call call, int slot, void **args) override
    {
      slot = QObject::qt_metacall(call, slot, args);
      if(slot < 0 || call != QMetaObject::InvokeMetaMethod) return slot;
      if(slot < static_cast<int>(wired.size())) fire(wired[slot], args);
      return -1;
    }
  private:
    void fire(QMetaMethod const &m, void **args)
    {
      auto const name{ m.name() };
      guard([&] {
        native_persistent_vector values;
        for(int i{}; i < m.parameterCount(); ++i)
          values = values.push_back(to_jank(QVariant{ m.parameterMetaType(i), args[i + 1] }));
        call_var("dispatch!", make_box(id), make_box(m.methodIndex()),
                 make_box<persistent_vector>(values), make_box(name.constData()));
      }, name.constData(), id);
    }
    long long id;
    std::vector<QMetaMethod> wired;
  };
  [[nodiscard]] inline bool connect(long long id, int method)
  {
    auto *o{ object(id) };
    receiver *r{};
    for(auto *child : o->children())
      if((r = dynamic_cast<receiver *>(child))) break;
    if(!r) r = new receiver{ o, id };
    return r->add(o->metaObject()->method(method));
  }

  inline void set_layout(long long id, char const *kind)
  {
    auto *w{ widget(id) };
    if(w->layout()) return;
    if(!std::strcmp(kind, "vbox")) new QVBoxLayout{ w };
    else if(!std::strcmp(kind, "hbox")) new QHBoxLayout{ w };
    else if(!std::strcmp(kind, "grid")) new QGridLayout{ w };
    else if(!std::strcmp(kind, "flow")) new FlowLayout{ w };
    else throw std::runtime_error{ "cljn-qt: unknown layout" };
  }
  // These widgets manage their own children, even when Qt also exposes
  // an internal layout. Never add pages directly to that layout.
  inline bool is_widget(long long id) { return object(id)->isWidgetType(); }
  inline bool scroll_area(long long id) { return qobject_cast<QScrollArea *>(object(id)); }
  inline bool container(long long id)
  {
    auto *p = object(id);
    return qobject_cast<QScrollArea *>(p) || qobject_cast<QStackedWidget *>(p)
        || qobject_cast<QTabWidget *>(p) || qobject_cast<QSplitter *>(p);
  }
  inline void tab_title(long long parent, long long child, object_ref title)
  {
    if(auto *tabs = qobject_cast<QTabWidget *>(object(parent)))
      tabs->setTabText(tabs->indexOf(widget(child)), conv::to_qstring(title));
  }
  // Child placement: a layout or a container's own slots (scroll content,
  // stack and tab pages, splitter panes). Public through cljn-qt.ui.
  [[nodiscard]] inline bool child_add(long long parent, long long child, int stretch, int row, int col,
                        object_ref title, long long replacing)
  {
    auto *p{ qobject_cast<QWidget *>(object(parent)) };
    auto *w{ qobject_cast<QWidget *>(object(child)) };
    auto *l{ p ? p->layout() : nullptr };
    if(!w || owned_window(w)) return false;
    auto *old = replacing ? qobject_cast<QWidget *>(object(replacing)) : nullptr;
    if(auto *area = qobject_cast<QScrollArea *>(p))
    {
      if(area->widget() == w) return true;
      if(area->widget() && area->widget() != old) return false;
      // setWidget would delete the old content synchronously. The reconciler
      // owns its retirement, just like a removed layout child.
      if(auto *previous = area->takeWidget()) previous->hide();
      area->setWidget(w);
    }
    else if(auto *tabs = qobject_cast<QTabWidget *>(p))
    {
      bool const selected = old && tabs->currentWidget() == old;
      if(tabs->indexOf(w) < 0) tabs->insertTab(old ? tabs->indexOf(old) : -1, w, conv::to_qstring(title));
      else tabs->setTabText(tabs->indexOf(w), conv::to_qstring(title));
      if(selected) tabs->setCurrentWidget(w);
    }
    else if(auto *stack = qobject_cast<QStackedWidget *>(p))
    {
      bool const selected = old && stack->currentWidget() == old;
      if(stack->indexOf(w) < 0) stack->insertWidget(old ? stack->indexOf(old) : -1, w);
      if(selected) stack->setCurrentWidget(w);
    }
    else if(auto *split = qobject_cast<QSplitter *>(p))
      split->insertWidget(old ? split->indexOf(old) : split->count(), w);
    else if(!l) return false;
    else if(auto *g{ qobject_cast<QGridLayout *>(l) }) g->addWidget(w, row, col);
    else if(auto *f{ dynamic_cast<FlowLayout *>(l) }) f->insertWidget(f->count(), w, stretch);
    else if(auto *b{ qobject_cast<QBoxLayout *>(l) }) b->addWidget(w, stretch);
    else return false;
    return true;
  }

  // Declarative trees (cljn-qt.ui).
  inline void reparent(long long id, long long parent)
  {
    auto *o{ object(id) };
    auto *p{ object(parent) };
    if(auto *w{ qobject_cast<QWidget *>(o) })
    {
      auto *pw{ qobject_cast<QWidget *>(p) };
      if(!pw) throw std::runtime_error{ "cljn-qt: widget parent is not a widget" };
      if(owned_window(w)) w->setParent(pw, w->windowFlags());
      else w->setParent(pw);
    }
    else o->setParent(p);
  }
  inline bool places_children(long long id)
  {
    auto *w{ qobject_cast<QWidget *>(object(id)) };
    return w && (w->layout() || container(id));
  }
  inline bool grid_add(long long parent, long long child, int row, int col, int rows, int cols)
  {
    auto *p{ qobject_cast<QWidget *>(object(parent)) };
    auto *w{ qobject_cast<QWidget *>(object(child)) };
    auto *g{ p ? qobject_cast<QGridLayout *>(p->layout()) : nullptr };
    if(!g || !w || owned_window(w)) return false;
    g->removeWidget(w); // moving within the grid
    g->addWidget(w, row, col, rows, cols);
    return true;
  }
  // Logical child index, not the index of a container's internal widgets.
  inline int child_index(long long parent, long long child)
  {
    auto *p{ qobject_cast<QWidget *>(object(parent)) };
    auto *w{ qobject_cast<QWidget *>(object(child)) };
    auto *l{ p ? p->layout() : nullptr };
    if(!w) return -1;
    if(auto *a = qobject_cast<QScrollArea *>(p)) return a->widget() == w ? 0 : -1;
    if(auto *t = qobject_cast<QTabWidget *>(p)) return t->indexOf(w);
    if(auto *s = qobject_cast<QStackedWidget *>(p)) return s->indexOf(w);
    if(auto *s = qobject_cast<QSplitter *>(p)) return s->indexOf(w);
    return l ? l->indexOf(w) : -1;
  }
  inline void layout_stretch(long long parent, long long child, int stretch)
  {
    if(auto *p = qobject_cast<QWidget *>(object(parent)))
    {
      if(auto *b = qobject_cast<QBoxLayout *>(p->layout()))
        b->setStretchFactor(widget(child), stretch);
      else if(auto *f = dynamic_cast<FlowLayout *>(p->layout()))
        f->setStretchFactor(widget(child), stretch);
    }
  }
  // Move an existing child without losing the current page or tab metadata.
  inline bool child_move(long long parent, long long child, int index, int stretch)
  {
    auto *p{ qobject_cast<QWidget *>(object(parent)) };
    auto *w{ qobject_cast<QWidget *>(object(child)) };
    auto *l{ p ? p->layout() : nullptr };
    if(!w || owned_window(w) || child_index(parent, child) < 0) return false;
    if(auto *tabs = qobject_cast<QTabWidget *>(p))
      tabs->tabBar()->moveTab(tabs->indexOf(w), index);
    else if(auto *stack = qobject_cast<QStackedWidget *>(p))
    {
      bool const selected = stack->currentWidget() == w;
      stack->removeWidget(w);
      stack->insertWidget(index, w);
      if(selected) stack->setCurrentWidget(w);
    }
    else if(auto *split = qobject_cast<QSplitter *>(p)) split->insertWidget(index, w);
    else if(!l) return false;
    else if(auto *b{ qobject_cast<QBoxLayout *>(l) })
    {
      b->removeWidget(w);
      b->insertWidget(index, w, stretch);
    }
    else if(auto *f{ dynamic_cast<FlowLayout *>(l) })
    {
      f->removeWidget(w);
      f->insertWidget(index, w, stretch);
    }
    else return false;
    return true;
  }
  /* Take child out of its layout or container slot, hide it and schedule its
   * deletion, in one step. Detaching without deleting is not offered: a
   * splitter pane can only leave by losing its parent, and a scroll area's
   * content by takeWidget, so a separate delete would leave a window where
   * the widget is an orphaned top-level. */
  inline void child_remove(long long parent, long long child)
  {
    if(!alive(child)) return;
    auto *o{ object(child) };
    auto *p{ alive(parent) ? qobject_cast<QWidget *>(object(parent)) : nullptr };
    auto *w{ qobject_cast<QWidget *>(o) };
    if(!w)
    {
      o->deleteLater();
      return;
    }
    if(owned_window(w))
    {
      w->hide();
      w->deleteLater();
      return;
    }
    if(auto *area = qobject_cast<QScrollArea *>(p))
    {
      if(area->widget() == w) area->takeWidget();
    }
    else if(auto *tabs = qobject_cast<QTabWidget *>(p)) tabs->removeTab(tabs->indexOf(w));
    else if(auto *stack = qobject_cast<QStackedWidget *>(p)) stack->removeWidget(w);
    else if(qobject_cast<QSplitter *>(p)) w->setParent(nullptr);
    else if(p && p->layout()) p->layout()->removeWidget(w);
    w->hide();
    w->deleteLater();
  }
  inline void layout_config(long long id, int spacing, int left, int top, int right, int bottom)
  {
    auto *w{ qobject_cast<QWidget *>(object(id)) };
    auto *l{ w ? w->layout() : nullptr };
    if(!l) throw std::runtime_error{ "cljn-qt: object has no layout" };
    if(spacing >= 0) l->setSpacing(spacing);
    if(left >= 0) l->setContentsMargins(left, top, right, bottom);
  }

  [[nodiscard]] inline bool post(long long job, int delay)
  {
    if(!qApp) return false;
    return QMetaObject::invokeMethod(qApp, [job, delay] {
      auto run{ [job] { guard([job] { call_var("run-job!", make_box(job)); }, "job", 0, "call"); } };
      if(delay <= 0)
      {
        run();
        return;
      }
      /* Not QTimer::singleShot: its timer is a child of the event dispatcher,
       * so one still pending (or not yet deleted) at exit is destroyed in
       * thread cleanup, after the JIT code of its slot is gone: a segfault.
       * An unparented timer that is still alive at exit is just leaked. */
      auto *t{ new QTimer };
      t->setSingleShot(true);
      QObject::connect(t, &QTimer::timeout, qApp, [t, run] {
        t->deleteLater();
        run();
      });
      t->start(delay);
    }, Qt::QueuedConnection);
  }
  inline void drain_deletes() { QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); }

  // Event hooks: one filter object per watched object. Qt-owned state is only
  // the watched id and the set of event types; handlers stay in ClojureNative atoms.
  inline object_ref event_data(QEvent *e)
  {
    auto const mouse_button = [](Qt::MouseButton b) -> char const * {
      switch(b)
      {
        case Qt::LeftButton: return "left";
        case Qt::RightButton: return "right";
        case Qt::MiddleButton: return "middle";
        case Qt::NoButton: return "none";
        default: return "other";
      }
    };
    auto const modifiers = [&](Qt::KeyboardModifiers m) {
      native_persistent_vector v;
      if(m & Qt::ShiftModifier) v = v.push_back(make_box("shift"));
      if(m & Qt::ControlModifier) v = v.push_back(make_box("control"));
      if(m & Qt::AltModifier) v = v.push_back(make_box("alt"));
      if(m & Qt::MetaModifier) v = v.push_back(make_box("meta"));
      return make_box<persistent_vector>(v);
    };
    native_persistent_vector kv;
    // Flat [name value ...]; ClojureNative turns names into keywords.
    auto put = [&](char const *k, object_ref v) { kv = kv.push_back(make_box(k)).push_back(v); };
    switch(e->type())
    {
      case QEvent::MouseButtonPress: case QEvent::MouseButtonRelease:
      case QEvent::MouseButtonDblClick: case QEvent::MouseMove:
      {
        auto *m = static_cast<QMouseEvent *>(e);
        put("x", make_box(m->position().x()));
        put("y", make_box(m->position().y()));
        put("button", make_box(mouse_button(m->button())));
        put("modifiers", modifiers(m->modifiers()));
        break;
      }
      case QEvent::Wheel:
      {
        auto *w = static_cast<QWheelEvent *>(e);
        put("x", make_box(w->position().x()));
        put("y", make_box(w->position().y()));
        put("delta-x", make_box(w->angleDelta().x()));
        put("delta-y", make_box(w->angleDelta().y()));
        put("modifiers", modifiers(w->modifiers()));
        break;
      }
      case QEvent::KeyPress: case QEvent::KeyRelease:
      {
        auto *k = static_cast<QKeyEvent *>(e);
        auto const key = QMetaEnum::fromType<Qt::Key>().valueToKey(k->key());
        put("key", key ? make_box(key) : make_box(static_cast<long long>(k->key())));
        put("text", str(k->text()));
        put("auto-repeat", make_box(k->isAutoRepeat()));
        put("modifiers", modifiers(k->modifiers()));
        break;
      }
      case QEvent::Resize:
      {
        auto *r = static_cast<QResizeEvent *>(e);
        put("width", make_box(r->size().width()));
        put("height", make_box(r->size().height()));
        put("old-width", make_box(r->oldSize().width()));
        put("old-height", make_box(r->oldSize().height()));
        break;
      }
      default: break;
    }
    return make_box<persistent_vector>(kv);
  }

  class event_hook final : public QObject
  {
  public:
    event_hook(QObject *watched, long long id) : QObject(watched), id(id)
    { setObjectName("_jqt_event_hook"); watched->installEventFilter(this); }
    std::vector<int> types; // QEvent::Type values with handlers
  protected:
    bool eventFilter(QObject *watched, QEvent *e) override
    {
      if(watched != parent()) return false;
      auto const t = static_cast<int>(e->type());
      if(std::find(types.begin(), types.end(), t) == types.end()) return false;
      bool consumed = false;
      guard([&] {
        auto const r{ call_var("dispatch-event!", make_box(id), make_box(t), event_data(e)) };
        consumed = jank::runtime::truthy(r);
        // :ignore consumes the event and marks it ignored, so Qt vetoes it.
        if(consumed && r.get_type() == jank::runtime::object_type::keyword) e->ignore();
      }, "event", id);
      return consumed;
    }
  private:
    long long id;
  };
  inline event_hook *hook(long long id, bool create)
  {
    auto *o{ object(id) };
    for(auto *child : o->children())
      if(auto *h = dynamic_cast<event_hook *>(child)) return h;
    return create ? new event_hook{ o, id } : nullptr;
  }
  inline int event_type(char const *name)
  {
    bool ok{};
    auto const v = QMetaEnum::fromType<QEvent::Type>().keyToValue(name, &ok);
    return ok ? v : -1;
  }
  inline object_ref event_type_name(int t)
  {
    auto const n = QMetaEnum::fromType<QEvent::Type>().valueToKey(t);
    return n ? make_box(n) : jank_nil;
  }
  inline void watch_event(long long id, int t, bool on)
  {
    auto *h = hook(id, on);
    if(!h) return;
    auto it = std::find(h->types.begin(), h->types.end(), t);
    if(on && it == h->types.end()) h->types.push_back(t);
    if(!on && it != h->types.end()) h->types.erase(it);
  }
}

/* QObject pointers in typed interop are ids (ADR: weak references). A result
 * becomes the object's id (nil for null). An argument takes an id or nil and
 * is checked with qobject_cast, so a wrong class or dead id throws
 * jqt::convert_error instead of passing a bad pointer. Ownership is not
 * transferred either way: Qt's parent rules apply, and an unparented object
 * returned from C++ lives until qt/destroy!. */
namespace jank::runtime
{
  template <typename T>
  requires(std::derived_from<T, QObject>)
  struct convert<T *>
  {
    static object_ref into_object(T *const p)
    {
      return p ? make_box(jqt::id_of(const_cast<std::remove_const_t<T> *>(p))) : object_ref{ jank_nil };
    }
    static T *from_object(object_ref const o)
    {
      if(o.is_nil()) return nullptr;
      if(!jqt::conv::is_int(o)) jqt::conv::fail("an object id or nil", o);
      auto const id{ to_int(o) };
      auto const it{ jqt::objects().find(id) };
      auto *obj{ it == jqt::objects().end() ? nullptr : it->second.data() };
      if(!obj) throw jqt::convert_error{ "cljn-qt: dead or unknown object id " + std::to_string(id) };
      auto *p{ qobject_cast<T *>(obj) };
      if(!p)
        throw jqt::convert_error{ std::string{ "cljn-qt: object " } + std::to_string(id) + " is a "
                                  + obj->metaObject()->className() + ", expected "
                                  + T::staticMetaObject.className() };
      return p;
    }
  };
}
