/**
 * @file Logger.cpp
 * @brief 日志记录器实现
 */

#include "log/Logger.h"

#include <QDir>
#include <QMutexLocker>
#include <QTextStream>

namespace wekey {

QString logLevelToString(LogLevel level) {
    switch (level) {
        case LogLevel::Debug:
            return "DEBUG";
        case LogLevel::Info:
            return "INFO";
        case LogLevel::Warn:
            return "WARN";
        case LogLevel::Error:
            return "ERROR";
    }
    return "INFO";
}

LogLevel stringToLogLevel(const QString& str) {
    QString lower = str.toLower();
    if (lower == "debug") {
        return LogLevel::Debug;
    } else if (lower == "info") {
        return LogLevel::Info;
    } else if (lower == "warn" || lower == "warning") {
        return LogLevel::Warn;
    } else if (lower == "error") {
        return LogLevel::Error;
    }
    return LogLevel::Info;
}

Logger& Logger::instance() {
    static Logger instance;
    return instance;
}

Logger::Logger() : QObject(nullptr), level_(LogLevel::Debug) {
    qRegisterMetaType<LogEntry>("LogEntry");
}

Logger::~Logger() {
    if (file_.isOpen()) {
        file_.close();
    }
}

void Logger::setLevel(LogLevel level) {
    level_ = level;
}

LogLevel Logger::level() const {
    return level_;
}

void Logger::setOutputPath(const QString& path) {
    QMutexLocker locker(&mutex_);

    if (file_.isOpen()) {
        file_.close();
    }

    if (path.isEmpty()) {
        return;
    }

    // 确保目录存在
    QDir dir = QFileInfo(path).absoluteDir();
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    file_.setFileName(path);
    if (!file_.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        qWarning("Logger: Failed to open log file: %s", qPrintable(path));
    }
}

void Logger::debug(const QString& message, const QString& source) {
    log(LogLevel::Debug, message, source);
}

void Logger::info(const QString& message, const QString& source) {
    log(LogLevel::Info, message, source);
}

void Logger::warn(const QString& message, const QString& source) {
    log(LogLevel::Warn, message, source);
}

void Logger::error(const QString& message, const QString& source) {
    log(LogLevel::Error, message, source);
}

void Logger::log(LogLevel level, const QString& message, const QString& source) {
    if (level < level_) {
        return;
    }

    LogEntry entry;
    entry.timestamp = QDateTime::currentDateTime();
    entry.level = level;
    entry.message = message;
    entry.source = source;

    writeToFile(entry);
    emit logAdded(entry);
}

void Logger::writeToFile(const LogEntry& entry) {
    QMutexLocker locker(&mutex_);

    if (!file_.isOpen()) {
        return;
    }

    QTextStream stream(&file_);
    stream << entry.timestamp.toString("yyyy-MM-dd hh:mm:ss.zzz") << " [" << logLevelToString(entry.level) << "] ";

    if (!entry.source.isEmpty()) {
        stream << "[" << entry.source << "] ";
    }

    stream << entry.message << "\n";
    stream.flush();
}

}  // namespace wekey
