#ifndef SNAPX_APP_STARTUPREGISTRATIONREPORT_H
#define SNAPX_APP_STARTUPREGISTRATIONREPORT_H

#include <QDebug>
#include <QString>

namespace snow_shot::app {

// Automatic startup reconciliation must not bring the application to the foreground.
inline void reportStartupRegistrationFailure(const QString& error) {
    qWarning().noquote() << error;
}

} // namespace snow_shot::app

#endif // SNAPX_APP_STARTUPREGISTRATIONREPORT_H
