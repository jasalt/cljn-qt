#pragma once
#include "kernel.hpp"
#include <QAbstractButton>
#include <QAbstractSlider>

// Synthetic user input for cljn-qt.test. Events are sent with
// QApplication::sendEvent, so they pass through event filters (cljn-qt
// handlers, item delegates) as a user's would.
namespace jqt_test
{
  inline Qt::KeyboardModifiers modifiers(int bits) { return Qt::KeyboardModifiers(bits); }

  inline void mouse(long long id, int type, double x, double y, int button, int buttons, int mods)
  {
    auto *w{ jqt::widget(id) };
    QPointF const p(x, y);
    QMouseEvent e(QEvent::Type(type), p, w->mapToGlobal(p), Qt::MouseButton(button),
                  Qt::MouseButtons(buttons), modifiers(mods));
    QApplication::sendEvent(w, &e);
  }

  inline void key(long long id, int type, int key, jqt::object_ref text, int mods)
  {
    QKeyEvent e(QEvent::Type(type), key, modifiers(mods), jqt::conv::to_qstring(text));
    QApplication::sendEvent(jqt::widget(id), &e);
  }

  // A Qt::Key from its name without the Key_ prefix ("Return", "PageUp", "F1"), or -1.
  inline int key_code(char const *name)
  {
    bool ok{};
    auto const n{ QMetaEnum::fromType<Qt::Key>().keyToValue((std::string{ "Key_" } + name).c_str(), &ok) };
    return ok ? n : -1;
  }

  // Replace a line edit's whole text in one edit, as a paste over a selection.
  inline void type_text(long long id, jqt::object_ref text)
  {
    auto *e{ qobject_cast<QLineEdit *>(jqt::object(id)) };
    if(!e) throw std::runtime_error{ "cljn-qt.test: type! needs a QLineEdit" };
    e->selectAll();
    e->insert(jqt::conv::to_qstring(text));
  }

  inline void click(long long id)
  {
    auto *b{ qobject_cast<QAbstractButton *>(jqt::object(id)) };
    if(!b) throw std::runtime_error{ "cljn-qt.test: click! needs a QAbstractButton" };
    b->click();
  }

  inline void leave(long long id)
  {
    QEvent e(QEvent::Leave);
    QApplication::sendEvent(jqt::widget(id), &e);
  }

  inline void settle() { QCoreApplication::processEvents(); }

  inline void drag(long long id, int v)
  {
    auto *s{ qobject_cast<QAbstractSlider *>(jqt::object(id)) };
    if(!s) throw std::runtime_error{ "cljn-qt.test: drag! needs a QAbstractSlider" };
    s->setSliderDown(true);
    s->setSliderPosition(v);
    s->setSliderDown(false);
  }
}
