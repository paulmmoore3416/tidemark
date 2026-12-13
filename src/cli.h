#pragma once

#include <QStringList>

// Headless commands, for scripts, status bars and AI agents. Each prints text
// for people or JSON with --json, and exits 0 on success, 1 on failure with
// the reason on stderr.
namespace Cli {

bool handles(const QString &command);
int run(const QStringList &arguments);
QString usage();

} // namespace Cli
