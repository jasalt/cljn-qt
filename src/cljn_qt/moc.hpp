#pragma once
#include "convert.hpp"
#include <QLibraryInfo>
#include <QProcess>
#include <QStringList>
#include <stdexcept>
#include <cstdio>

namespace jqt_moc
{
  // Runs during macro expansion, not in the application's event loop.
  inline jank::runtime::object_ref generate(jank::runtime::object_ref source_text, jank::runtime::object_ref options)
  {
    // moc and the C++ compiler would stop at, or misread, a NUL.
    auto const source{ QByteArray::fromStdString(jqt::conv::plain_text(source_text)) };
    auto executable{ qEnvironmentVariable("JQT_MOC") };
    if(executable.isEmpty())
      executable = QLibraryInfo::path(QLibraryInfo::LibraryExecutablesPath) + "/moc";
    QProcess process;
    auto args{ QStringList{ "-i", "-DQT_NO_KEYWORDS" } + QProcess::splitCommand(QString::fromStdString(jqt::conv::plain_text(options))) };
    process.start(executable, args);
    if(!process.waitForStarted(10000))
      throw std::runtime_error("cljn-qt moc: " + process.errorString().toStdString());
    process.write(source);
    process.closeWriteChannel();
    if(!process.waitForFinished(30000))
    {
      process.kill();
      process.waitForFinished();
      throw std::runtime_error("cljn-qt moc: process timed out or failed: " + process.errorString().toStdString());
    }
    auto diagnostics{ process.readAllStandardError() };
    if(process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
      throw std::runtime_error("cljn-qt moc: " + diagnostics.toStdString());
    if(!diagnostics.isEmpty()) fprintf(stderr, "%s", diagnostics.constData());
    auto generated{ process.readAllStandardOutput() };
    if(generated.isEmpty()) throw std::runtime_error("cljn-qt moc: no meta-object code generated");
    auto combined{ source + '\n' + generated };
    return jank::runtime::make_box(combined.constData());
  }
}
