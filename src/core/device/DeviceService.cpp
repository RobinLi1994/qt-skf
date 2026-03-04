/**
 * @file DeviceService.cpp
 * @brief 设备服务实现
 */

#include "DeviceService.h"

#include <QThread>

#include "plugin/PluginManager.h"

namespace wekey {

DeviceService& DeviceService::instance() {
    // 故意使用堆分配、永不释放（intentional leak singleton）。
    // DeviceService 持有监听线程，libusb 的 poll() 阻塞调用无法被
    // pthread_cancel 可靠中断（libusb 内部会临时 DISABLE 取消点）。
    // Qt 6.10 将 QThread::~QThread() 中"线程仍在运行"从 qWarning 改为
    // qFatal，若析构时线程未退出则直接 abort。
    // 解法：永不析构此对象，进程退出时由 OS 统一回收所有线程，QThread
    // 析构不会被调用，crash 彻底消除。
    static DeviceService* instance = new DeviceService();
    return *instance;
}

DeviceService::DeviceService() : QObject(nullptr) {
    // 连接只做一次：线程启动后执行监听循环。
    // 不传 context 对象，lambda 以 DirectConnection 在监听线程直接执行，
    // 避免被 queue 到主线程导致 UI 阻塞。
    QObject::connect(&monitorThread_, &QThread::started, [this]() {
        monitorLoop();
    });
}

DeviceService::~DeviceService() {
    stopDeviceMonitor();
}

Result<QList<DeviceInfo>> DeviceService::enumDevices(bool login, bool emitSignals) {
    auto* plugin = PluginManager::instance().activePlugin();
    if (!plugin) {
        return Result<QList<DeviceInfo>>::err(
            Error(Error::NoActiveModule, "驱动模块未激活", "DeviceService::enumDevices"));
    }
    auto result = plugin->enumDevices(login);
    if (result.isOk() && emitSignals) {
        emit deviceListChanged();
    }
    return result;
}

Result<void> DeviceService::changeDeviceAuth(const QString& devName, const QString& oldPin, const QString& newPin) {
    auto* plugin = PluginManager::instance().activePlugin();
    if (!plugin) {
        return Result<void>::err(
            Error(Error::NoActiveModule, "驱动模块未激活", "DeviceService::changeDeviceAuth"));
    }
    return plugin->changeDeviceAuth(devName, oldPin, newPin);
}

Result<void> DeviceService::setDeviceLabel(const QString& devName, const QString& label) {
    auto* plugin = PluginManager::instance().activePlugin();
    if (!plugin) {
        return Result<void>::err(
            Error(Error::NoActiveModule, "驱动模块未激活", "DeviceService::setDeviceLabel"));
    }
    return plugin->setDeviceLabel(devName, label);
}

void DeviceService::startDeviceMonitor() {
    if (monitoring_) {
        return;  // 已在监听，monitorLoop 会自动跟随当前激活插件
    }
    if (monitorThread_.isRunning()) {
        return;  // 旧线程仍在收尾，等其自然退出后由下次激活再启动
    }
    monitoring_ = true;
    monitorThread_.start();
}

void DeviceService::stopDeviceMonitor() {
    if (!monitoring_) {
        return;
    }
    monitoring_ = false;
    if (!monitorThread_.isRunning()) {
        return;
    }
    // WaitForDevEvent 是阻塞调用，quit() 无法中断。
    // 先 terminate()（macOS: pthread_cancel，Windows: TerminateThread），
    // 再 wait(2000) 等线程退出；2 秒后仍未退出则放弃等待，由 OS 在进程退出时回收。
    monitorThread_.terminate();
    monitorThread_.wait(2000);
}

bool DeviceService::isMonitoring() const {
    return monitoring_;
}

void DeviceService::monitorLoop() {
    while (monitoring_) {
        // 每轮重新获取激活插件，支持运行时删除/切换模块后自动跟随新插件。
        // 必须使用 shared_ptr 而非原始指针：waitForDeviceEvent() 是阻塞调用，
        // 若调用期间 unregisterPlugin() 移除了 shared_ptr，原始指针会变成野指针，
        // 函数返回后访问 this（如 onDeviceRemoved）导致 EXC_BAD_ACCESS。
        // shared_ptr 持有强引用，确保 SkfPlugin 在整个阻塞调用期间保持存活。
        auto plugin = PluginManager::instance().activePluginShared();
        if (!plugin) {
            QThread::msleep(200);
            continue;
        }

        auto result = plugin->waitForDeviceEvent();
        if (result.isErr()) {
            if (!monitoring_) break;
            QThread::msleep(100);
            continue;
        }

        int event = result.value();
        if (event == static_cast<int>(DeviceEvent::Inserted)) {
            emit deviceInserted({});
            emit deviceListChanged();
        } else if (event == static_cast<int>(DeviceEvent::Removed)) {
            emit deviceRemoved({});
            emit deviceListChanged();
        }
    }
}

}  // namespace wekey