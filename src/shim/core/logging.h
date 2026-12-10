// Stand-in for Clementine's core/logging.h: qLog(Level) << ... goes to qDebug.
#pragma once
#include <QDebug>
#define qLog(level) qDebug().noquote() << "[" #level "]"
