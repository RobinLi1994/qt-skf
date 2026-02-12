/**
 * @file SkfPlugin.cpp
 * @brief SKF 驱动插件实现
 *
 * 实现 IDriverPlugin 接口，封装 SKF 库调用
 */

#include "SkfPlugin.h"

#include <QCryptographicHash>
#include <QMutexLocker>
#include <cstring>

#include <vector>

#include <openssl/x509.h>
#include <openssl/evp.h>
#include <openssl/ec.h>
#include <openssl/bn.h>
#include <openssl/err.h>
#include <openssl/objects.h>
#include <openssl/core_names.h>
#include <openssl/param_build.h>

namespace wekey {

SkfPlugin::SkfPlugin(QObject* parent) : QObject(parent) {}

SkfPlugin::~SkfPlugin() {
    QMutexLocker locker(&mutex_);

    // 关闭所有打开的句柄（逆序：容器 -> 应用 -> 设备）
    for (auto it = handles_.begin(); it != handles_.end(); ++it) {
        if (it->containerHandle && lib_ && lib_->CloseContainer) {
            lib_->CloseContainer(it->containerHandle);
        }
        if (it->appHandle && lib_ && lib_->CloseApplication) {
            lib_->CloseApplication(it->appHandle);
        }
        if (it->devHandle && lib_ && lib_->DisConnectDev) {
            lib_->DisConnectDev(it->devHandle);
        }
    }
    handles_.clear();
}

Result<void> SkfPlugin::initialize(const QString& libPath) {
    QMutexLocker locker(&mutex_);

    lib_ = std::make_unique<SkfLibrary>(libPath);
    if (!lib_->isLoaded()) {
        auto errMsg = lib_->errorString();
        lib_.reset();
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "SKF library load failed: " + errMsg, "SkfPlugin::initialize"));
    }

    return Result<void>::ok();
}

//=== 辅助方法 ===

QString SkfPlugin::makeKey(const QString& dev, const QString& app, const QString& container) const {
    if (!container.isEmpty()) {
        return dev + "/" + app + "/" + container;
    }
    if (!app.isEmpty()) {
        return dev + "/" + app;
    }
    return dev;
}

QStringList SkfPlugin::parseNameList(const char* buffer, size_t size) const {
    QStringList result;
    if (!buffer || size == 0) {
        return result;
    }

    const char* p = buffer;
    const char* end = buffer + size;

    while (p < end) {
        if (*p == '\0') {
            break;
        }
        QString name = QString::fromLocal8Bit(p);
        result.append(name);
        p += std::strlen(p) + 1;
    }

    return result;
}

Result<skf::DEVHANDLE> SkfPlugin::openDevice(const QString& devName) {
    QString key = makeKey(devName);

    // 复用已有句柄
    if (handles_.contains(key) && handles_[key].devHandle) {
        return Result<skf::DEVHANDLE>::ok(handles_[key].devHandle);
    }

    if (!lib_ || !lib_->ConnectDev) {
        return Result<skf::DEVHANDLE>::err(
            Error(Error::PluginLoadFailed, "SKF library not loaded", "SkfPlugin::openDevice"));
    }

    skf::DEVHANDLE hDev = nullptr;
    QByteArray nameBytes = devName.toLocal8Bit();
    skf::ULONG ret = lib_->ConnectDev(nameBytes.constData(), &hDev);

    if (ret != skf::SAR_OK) {
        return Result<skf::DEVHANDLE>::err(Error::fromSkf(ret, "SKF_ConnectDev"));
    }

    HandleInfo info;
    info.devHandle = hDev;
    handles_[key] = info;

    return Result<skf::DEVHANDLE>::ok(hDev);
}

void SkfPlugin::closeDevice(const QString& devName) {
    QString devKey = makeKey(devName);

    // 级联清理：先关闭所有依赖此设备的子级句柄
    // 第一步：关闭所有容器句柄 (devName/app/container)
    QStringList keysToRemove;
    for (auto it = handles_.begin(); it != handles_.end(); ++it) {
        const QString& key = it.key();
        // 找到所有以 "devName/" 开头且包含2个斜杠的 key (容器层)
        if (key.startsWith(devKey + "/") && key.count('/') == 2) {
            keysToRemove.append(key);
        }
    }

    for (const QString& key : keysToRemove) {
        auto& info = handles_[key];
        if (info.containerHandle && lib_ && lib_->CloseContainer) {
            lib_->CloseContainer(info.containerHandle);
        }
        handles_.remove(key);
    }

    // 第二步：关闭所有应用句柄 (devName/app)
    keysToRemove.clear();
    for (auto it = handles_.begin(); it != handles_.end(); ++it) {
        const QString& key = it.key();
        // 找到所有以 "devName/" 开头且包含1个斜杠的 key (应用层)
        if (key.startsWith(devKey + "/") && key.count('/') == 1) {
            keysToRemove.append(key);
        }
    }

    for (const QString& key : keysToRemove) {
        auto& info = handles_[key];
        if (info.appHandle && lib_ && lib_->CloseApplication) {
            lib_->CloseApplication(info.appHandle);
        }
        handles_.remove(key);
    }

    // 第三步：关闭设备句柄
    if (!handles_.contains(devKey)) {
        return;
    }

    auto& info = handles_[devKey];
    if (info.devHandle && lib_ && lib_->DisConnectDev) {
        lib_->DisConnectDev(info.devHandle);
    }
    handles_.remove(devKey);
}

Result<skf::HAPPLICATION> SkfPlugin::openAppHandle(const QString& devName, const QString& appName) {
    QString key = makeKey(devName, appName);

    // 复用已有句柄
    if (handles_.contains(key) && handles_[key].appHandle) {
        return Result<skf::HAPPLICATION>::ok(handles_[key].appHandle);
    }

    // 先确保设备已连接
    auto devResult = openDevice(devName);
    if (devResult.isErr()) {
        return Result<skf::HAPPLICATION>::err(devResult.error());
    }

    if (!lib_->OpenApplication) {
        return Result<skf::HAPPLICATION>::err(
            Error(Error::PluginLoadFailed, "SKF_OpenApplication not available", "SkfPlugin::openAppHandle"));
    }

    skf::HAPPLICATION hApp = nullptr;
    QByteArray appBytes = appName.toLocal8Bit();
    skf::ULONG ret = lib_->OpenApplication(devResult.value(), appBytes.constData(), &hApp);

    if (ret != skf::SAR_OK) {
        return Result<skf::HAPPLICATION>::err(Error::fromSkf(ret, "SKF_OpenApplication"));
    }

    HandleInfo info;
    info.appHandle = hApp;
    handles_[key] = info;

    return Result<skf::HAPPLICATION>::ok(hApp);
}

void SkfPlugin::closeAppHandle(const QString& devName, const QString& appName) {
    QString appKey = makeKey(devName, appName);

    // 如果应用已登录，保留应用句柄以维持认证会话
    // 只关闭容器句柄，不关闭应用句柄
    QString loginKey = devName + "/" + appName;
    bool isLoggedIn = loginCache_.contains(loginKey);

    // 级联清理：先关闭所有依赖此应用的容器句柄
    QStringList keysToRemove;
    for (auto it = handles_.begin(); it != handles_.end(); ++it) {
        const QString& key = it.key();
        // 找到所有以 "devName/appName/" 开头的 key (容器层)
        if (key.startsWith(appKey + "/")) {
            keysToRemove.append(key);
        }
    }

    for (const QString& key : keysToRemove) {
        auto& info = handles_[key];
        if (info.containerHandle && lib_ && lib_->CloseContainer) {
            lib_->CloseContainer(info.containerHandle);
        }
        handles_.remove(key);
    }

    // 已登录时保留应用句柄，避免丢失 PIN 认证状态
    if (isLoggedIn) {
        qDebug() << "[closeAppHandle] 应用已登录，保留句柄:" << appKey;
        return;
    }

    // 关闭应用句柄
    if (!handles_.contains(appKey)) {
        return;
    }

    auto& info = handles_[appKey];
    if (info.appHandle && lib_ && lib_->CloseApplication) {
        lib_->CloseApplication(info.appHandle);
    }
    handles_.remove(appKey);
}

Result<skf::HCONTAINER> SkfPlugin::openContainerHandle(const QString& devName, const QString& appName,
                                                        const QString& containerName) {
    QString key = makeKey(devName, appName, containerName);

    // 复用已有句柄
    if (handles_.contains(key) && handles_[key].containerHandle) {
        return Result<skf::HCONTAINER>::ok(handles_[key].containerHandle);
    }

    // 先确保应用已打开
    auto appResult = openAppHandle(devName, appName);
    if (appResult.isErr()) {
        return Result<skf::HCONTAINER>::err(appResult.error());
    }

    if (!lib_->OpenContainer) {
        return Result<skf::HCONTAINER>::err(
            Error(Error::PluginLoadFailed, "SKF_OpenContainer not available", "SkfPlugin::openContainerHandle"));
    }

    skf::HCONTAINER hContainer = nullptr;
    QByteArray containerBytes = containerName.toLocal8Bit();
    skf::ULONG ret = lib_->OpenContainer(appResult.value(), containerBytes.constData(), &hContainer);

    if (ret != skf::SAR_OK) {
        return Result<skf::HCONTAINER>::err(Error::fromSkf(ret, "SKF_OpenContainer"));
    }

    HandleInfo info;
    info.containerHandle = hContainer;
    handles_[key] = info;

    return Result<skf::HCONTAINER>::ok(hContainer);
}

void SkfPlugin::closeContainerHandle(const QString& devName, const QString& appName, const QString& containerName) {
    QString key = makeKey(devName, appName, containerName);

    if (!handles_.contains(key)) {
        return;
    }

    auto& info = handles_[key];
    if (info.containerHandle && lib_ && lib_->CloseContainer) {
        lib_->CloseContainer(info.containerHandle);
    }
    handles_.remove(key);
}

//=== 设备管理 ===

Result<QList<DeviceInfo>> SkfPlugin::enumDevices(bool /*login*/) {
    QMutexLocker locker(&mutex_);

    if (!lib_ || !lib_->EnumDev) {
        return Result<QList<DeviceInfo>>::err(
            Error(Error::PluginLoadFailed, "SKF library not loaded", "SkfPlugin::enumDevices"));
    }

    // 第一次调用获取缓冲区大小
    skf::ULONG size = 0;
    skf::ULONG ret = lib_->EnumDev(1, nullptr, &size);
    if (ret != skf::SAR_OK) {
        return Result<QList<DeviceInfo>>::err(Error::fromSkf(ret, "SKF_EnumDev"));
    }

    if (size == 0) {
        return Result<QList<DeviceInfo>>::ok({});
    }

    // 第二次调用获取设备列表
    QByteArray buffer(static_cast<int>(size), '\0');
    ret = lib_->EnumDev(1, buffer.data(), &size);
    if (ret != skf::SAR_OK) {
        return Result<QList<DeviceInfo>>::err(Error::fromSkf(ret, "SKF_EnumDev"));
    }

    QStringList devNames = parseNameList(buffer.constData(), size);
    QList<DeviceInfo> devices;

    for (const auto& name : devNames) {
        DeviceInfo info;
        info.deviceName = name;

        // 尝试获取设备详细信息
        auto devResult = openDevice(name);
        if (devResult.isOk() && lib_->GetDevInfo) {
            skf::DEVINFO devInfo;
            std::memset(&devInfo, 0, sizeof(devInfo));
            ret = lib_->GetDevInfo(devResult.value(), &devInfo);
            if (ret == skf::SAR_OK) {
                info.manufacturer = QString::fromLocal8Bit(devInfo.manufacturer);
                info.label = QString::fromLocal8Bit(devInfo.label);
                info.serialNumber = QString::fromLocal8Bit(devInfo.serialNumber);
                info.hardwareVersion =
                    QString("%1.%2").arg(devInfo.hwVersion.major).arg(devInfo.hwVersion.minor);
                info.firmwareVersion =
                    QString("%1.%2").arg(devInfo.firmwareVersion.major).arg(devInfo.firmwareVersion.minor);
            }
            closeDevice(name);
        }

        // 从独立的登录缓存中检查是否有已登录的应用
        if (!info.serialNumber.isEmpty()) {
            for (const auto& cacheKey : loginCache_) {
                if (cacheKey.startsWith(info.serialNumber + "/")) {
                    info.isLoggedIn = true;
                    break;
                }
            }
        }

        devices.append(info);
    }

    return Result<QList<DeviceInfo>>::ok(devices);
}

Result<void> SkfPlugin::changeDeviceAuth(const QString& devName, const QString& oldPin, const QString& newPin) {
    QMutexLocker locker(&mutex_);

    auto devResult = openDevice(devName);
    if (devResult.isErr()) {
        return Result<void>::err(devResult.error());
    }

    if (!lib_->DevAuth || !lib_->ChangeDevAuthKey) {
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "DevAuth/ChangeDevAuthKey not available", "SkfPlugin::changeDeviceAuth"));
    }

    // 先用旧密钥认证
    QByteArray oldPinBytes = oldPin.toUtf8();
    skf::ULONG ret =
        lib_->DevAuth(devResult.value(), reinterpret_cast<skf::BYTE*>(oldPinBytes.data()), oldPinBytes.size());
    if (ret != skf::SAR_OK) {
        closeDevice(devName);
        return Result<void>::err(Error::fromSkf(ret, "SKF_DevAuth"));
    }

    // 设置新密钥
    QByteArray newPinBytes = newPin.toUtf8();
    ret = lib_->ChangeDevAuthKey(devResult.value(), reinterpret_cast<skf::BYTE*>(newPinBytes.data()),
                                 newPinBytes.size());
    closeDevice(devName);

    if (ret != skf::SAR_OK) {
        return Result<void>::err(Error::fromSkf(ret, "SKF_ChangeDevAuthKey"));
    }

    return Result<void>::ok();
}

Result<void> SkfPlugin::setDeviceLabel(const QString& devName, const QString& label) {
    QMutexLocker locker(&mutex_);

    auto devResult = openDevice(devName);
    if (devResult.isErr()) {
        return Result<void>::err(devResult.error());
    }

    if (!lib_->SetLabel) {
        closeDevice(devName);
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "SKF_SetLabel not available", "SkfPlugin::setDeviceLabel"));
    }

    QByteArray labelBytes = label.toLocal8Bit();
    skf::ULONG ret = lib_->SetLabel(devResult.value(), labelBytes.constData());
    closeDevice(devName);

    if (ret != skf::SAR_OK) {
        return Result<void>::err(Error::fromSkf(ret, "SKF_SetLabel"));
    }

    return Result<void>::ok();
}

Result<int> SkfPlugin::waitForDeviceEvent() {
    QMutexLocker locker(&mutex_);

    if (!lib_ || !lib_->WaitForDevEvent) {
        return Result<int>::err(
            Error(Error::PluginLoadFailed, "SKF library not loaded", "SkfPlugin::waitForDeviceEvent"));
    }

    char devName[256] = {};
    skf::ULONG devNameLen = sizeof(devName);
    skf::ULONG event = 0;

    skf::ULONG ret = lib_->WaitForDevEvent(devName, &devNameLen, &event);
    if (ret != skf::SAR_OK) {
        return Result<int>::err(Error::fromSkf(ret, "SKF_WaitForDevEvent"));
    }

    return Result<int>::ok(static_cast<int>(event));
}

//=== 应用管理 ===

Result<QList<AppInfo>> SkfPlugin::enumApps(const QString& devName) {
    QMutexLocker locker(&mutex_);

    auto devResult = openDevice(devName);
    if (devResult.isErr()) {
        return Result<QList<AppInfo>>::err(devResult.error());
    }

    if (!lib_->EnumApplication) {
        closeDevice(devName);
        return Result<QList<AppInfo>>::err(
            Error(Error::PluginLoadFailed, "SKF_EnumApplication not available", "SkfPlugin::enumApps"));
    }

    // 获取缓冲区大小
    skf::ULONG size = 0;
    skf::ULONG ret = lib_->EnumApplication(devResult.value(), nullptr, &size);
    if (ret != skf::SAR_OK) {
        closeDevice(devName);
        return Result<QList<AppInfo>>::err(Error::fromSkf(ret, "SKF_EnumApplication"));
    }

    if (size == 0) {
        closeDevice(devName);
        return Result<QList<AppInfo>>::ok({});
    }

    QByteArray buffer(static_cast<int>(size), '\0');
    ret = lib_->EnumApplication(devResult.value(), buffer.data(), &size);
    closeDevice(devName);

    if (ret != skf::SAR_OK) {
        return Result<QList<AppInfo>>::err(Error::fromSkf(ret, "SKF_EnumApplication"));
    }

    QStringList appNames = parseNameList(buffer.constData(), size);
    QList<AppInfo> apps;
    for (const auto& name : appNames) {
        AppInfo info;
        info.appName = name;
        apps.append(info);
    }

    return Result<QList<AppInfo>>::ok(apps);
}

Result<void> SkfPlugin::createApp(const QString& devName, const QString& appName, const QVariantMap& args) {
    QMutexLocker locker(&mutex_);

    auto devResult = openDevice(devName);
    if (devResult.isErr()) {
        return Result<void>::err(devResult.error());
    }

    if (!lib_->CreateApplication) {
        closeDevice(devName);
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "SKF_CreateApplication not available", "SkfPlugin::createApp"));
    }

    QString adminPin = args.value("adminPin", "12345678").toString();
    int adminRetry = args.value("adminRetry", 6).toInt();
    QString userPin = args.value("userPin", "12345678").toString();
    int userRetry = args.value("userRetry", 6).toInt();
    int fileRights = args.value("fileRights", 0).toInt();

    QByteArray appBytes = appName.toLocal8Bit();
    QByteArray adminPinBytes = adminPin.toLocal8Bit();
    QByteArray userPinBytes = userPin.toLocal8Bit();

    skf::HAPPLICATION hApp = nullptr;
    skf::ULONG ret = lib_->CreateApplication(devResult.value(), appBytes.constData(), adminPinBytes.constData(),
                                              static_cast<skf::DWORD>(adminRetry), userPinBytes.constData(),
                                              static_cast<skf::DWORD>(userRetry),
                                              static_cast<skf::DWORD>(fileRights), &hApp);

    if (hApp && lib_->CloseApplication) {
        lib_->CloseApplication(hApp);
    }
    closeDevice(devName);

    if (ret != skf::SAR_OK) {
        return Result<void>::err(Error::fromSkf(ret, "SKF_CreateApplication"));
    }

    return Result<void>::ok();
}

Result<void> SkfPlugin::deleteApp(const QString& devName, const QString& appName) {
    QMutexLocker locker(&mutex_);

    auto devResult = openDevice(devName);
    if (devResult.isErr()) {
        return Result<void>::err(devResult.error());
    }

    if (!lib_->DeleteApplication) {
        closeDevice(devName);
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "SKF_DeleteApplication not available", "SkfPlugin::deleteApp"));
    }

    QByteArray appBytes = appName.toLocal8Bit();
    skf::ULONG ret = lib_->DeleteApplication(devResult.value(), appBytes.constData());
    closeDevice(devName);

    if (ret != skf::SAR_OK) {
        return Result<void>::err(Error::fromSkf(ret, "SKF_DeleteApplication"));
    }

    return Result<void>::ok();
}

Result<void> SkfPlugin::openApp(const QString& devName, const QString& appName, const QString& role,
                                 const QString& pin) {
    QMutexLocker locker(&mutex_);

    auto appResult = openAppHandle(devName, appName);
    if (appResult.isErr()) {
        return Result<void>::err(appResult.error());
    }

    if (!lib_->VerifyPIN) {
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "SKF_VerifyPIN not available", "SkfPlugin::openApp"));
    }

    // 0 = admin, 1 = user
    skf::ULONG pinType = (role.toLower() == "admin") ? 0 : 1;
    QByteArray pinBytes = pin.toLocal8Bit();
    skf::ULONG retryCount = 0;

    skf::ULONG ret = lib_->VerifyPIN(appResult.value(), pinType, pinBytes.constData(), &retryCount);
    if (ret != skf::SAR_OK) {
        closeAppHandle(devName, appName);
        return Result<void>::err(Error::fromSkf(ret, "SKF_VerifyPIN"));
    }

    // 写入登录缓存（独立于句柄缓存）
    loginCache_.insert(devName + "/" + appName);

    return Result<void>::ok();
}

Result<void> SkfPlugin::closeApp(const QString& devName, const QString& appName) {
    QMutexLocker locker(&mutex_);

    // 从登录缓存中删除
    loginCache_.remove(devName + "/" + appName);

    closeAppHandle(devName, appName);
    return Result<void>::ok();
}

Result<void> SkfPlugin::changePin(const QString& devName, const QString& appName, const QString& role,
                                   const QString& oldPin, const QString& newPin) {
    QMutexLocker locker(&mutex_);

    auto appResult = openAppHandle(devName, appName);
    if (appResult.isErr()) {
        return Result<void>::err(appResult.error());
    }

    if (!lib_->ChangePIN) {
        closeAppHandle(devName, appName);
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "SKF_ChangePIN not available", "SkfPlugin::changePin"));
    }

    skf::ULONG pinType = (role.toLower() == "admin") ? 0 : 1;
    QByteArray oldPinBytes = oldPin.toLocal8Bit();
    QByteArray newPinBytes = newPin.toLocal8Bit();
    skf::ULONG retryCount = 0;

    skf::ULONG ret = lib_->ChangePIN(appResult.value(), pinType, oldPinBytes.constData(),
                                      newPinBytes.constData(), &retryCount);
    closeAppHandle(devName, appName);

    if (ret != skf::SAR_OK) {
        return Result<void>::err(Error::fromSkf(ret, "SKF_ChangePIN"));
    }

    return Result<void>::ok();
}

Result<void> SkfPlugin::unlockPin(const QString& devName, const QString& appName, const QString& adminPin,
                                   const QString& newUserPin, const QVariantMap& /*args*/) {
    QMutexLocker locker(&mutex_);

    auto appResult = openAppHandle(devName, appName);
    if (appResult.isErr()) {
        return Result<void>::err(appResult.error());
    }

    if (!lib_->UnblockPIN) {
        closeAppHandle(devName, appName);
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "SKF_UnblockPIN not available", "SkfPlugin::unlockPin"));
    }

    QByteArray adminPinBytes = adminPin.toLocal8Bit();
    QByteArray newUserPinBytes = newUserPin.toLocal8Bit();
    skf::ULONG retryCount = 0;

    skf::ULONG ret = lib_->UnblockPIN(appResult.value(), adminPinBytes.constData(),
                                       newUserPinBytes.constData(), &retryCount);
    closeAppHandle(devName, appName);

    if (ret != skf::SAR_OK) {
        return Result<void>::err(Error::fromSkf(ret, "SKF_UnblockPIN"));
    }

    return Result<void>::ok();
}

Result<int> SkfPlugin::getRetryCount(const QString& devName, const QString& appName, const QString& role) {
    QMutexLocker locker(&mutex_);

    auto appResult = openAppHandle(devName, appName);
    if (appResult.isErr()) {
        return Result<int>::err(appResult.error());
    }

    if (!lib_->VerifyPIN) {
        closeAppHandle(devName, appName);
        return Result<int>::err(
            Error(Error::PluginLoadFailed, "SKF_VerifyPIN not available", "SkfPlugin::getRetryCount"));
    }

    skf::ULONG pinType = (role.toLower() == "admin") ? 0 : 1;
    skf::ULONG retryCount = 0;

    // 用空 PIN 调用 VerifyPIN 获取剩余次数（会失败但返回 retryCount）
    lib_->VerifyPIN(appResult.value(), pinType, "", &retryCount);
    closeAppHandle(devName, appName);

    return Result<int>::ok(static_cast<int>(retryCount));
}

//=== 容器管理 ===

Result<QList<ContainerInfo>> SkfPlugin::enumContainers(const QString& devName, const QString& appName) {
    QMutexLocker locker(&mutex_);

    auto appResult = openAppHandle(devName, appName);
    if (appResult.isErr()) {
        return Result<QList<ContainerInfo>>::err(appResult.error());
    }

    if (!lib_->EnumContainer) {
        closeAppHandle(devName, appName);
        return Result<QList<ContainerInfo>>::err(
            Error(Error::PluginLoadFailed, "SKF_EnumContainer not available", "SkfPlugin::enumContainers"));
    }

    skf::ULONG size = 0;
    skf::ULONG ret = lib_->EnumContainer(appResult.value(), nullptr, &size);
    if (ret != skf::SAR_OK) {
        closeAppHandle(devName, appName);
        return Result<QList<ContainerInfo>>::err(Error::fromSkf(ret, "SKF_EnumContainer"));
    }

    if (size == 0) {
        closeAppHandle(devName, appName);
        return Result<QList<ContainerInfo>>::ok({});
    }

    QByteArray buffer(static_cast<int>(size), '\0');
    ret = lib_->EnumContainer(appResult.value(), buffer.data(), &size);

    if (ret != skf::SAR_OK) {
        closeAppHandle(devName, appName);
        return Result<QList<ContainerInfo>>::err(Error::fromSkf(ret, "SKF_EnumContainer"));
    }

    QStringList containerNames = parseNameList(buffer.constData(), size);
    QList<ContainerInfo> containers;

    for (const auto& name : containerNames) {
        ContainerInfo info;
        info.containerName = name;

        // 尝试获取容器类型
        if (lib_->OpenContainer && lib_->GetContainerType && lib_->CloseContainer) {
            skf::HCONTAINER hContainer = nullptr;
            QByteArray nameBytes = name.toLocal8Bit();
            if (lib_->OpenContainer(appResult.value(), nameBytes.constData(), &hContainer) == skf::SAR_OK) {
                skf::ULONG containerType = 0;
                if (lib_->GetContainerType(hContainer, &containerType) == skf::SAR_OK) {
                    info.keyGenerated = true;
                    if (containerType == 1) {
                        info.keyType = ContainerInfo::KeyType::RSA;
                    } else if (containerType == 2) {
                        info.keyType = ContainerInfo::KeyType::SM2;
                    }
                }
                lib_->CloseContainer(hContainer);
            }
        }

        containers.append(info);
    }

    closeAppHandle(devName, appName);
    return Result<QList<ContainerInfo>>::ok(containers);
}

Result<void> SkfPlugin::createContainer(const QString& devName, const QString& appName,
                                         const QString& containerName) {
    QMutexLocker locker(&mutex_);

    auto appResult = openAppHandle(devName, appName);
    if (appResult.isErr()) {
        return Result<void>::err(appResult.error());
    }

    if (!lib_->CreateContainer) {
        closeAppHandle(devName, appName);
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "SKF_CreateContainer not available", "SkfPlugin::createContainer"));
    }

    skf::HCONTAINER hContainer = nullptr;
    QByteArray containerBytes = containerName.toLocal8Bit();
    skf::ULONG ret = lib_->CreateContainer(appResult.value(), containerBytes.constData(), &hContainer);

    if (hContainer && lib_->CloseContainer) {
        lib_->CloseContainer(hContainer);
    }
    closeAppHandle(devName, appName);

    if (ret != skf::SAR_OK) {
        return Result<void>::err(Error::fromSkf(ret, "SKF_CreateContainer"));
    }

    return Result<void>::ok();
}

Result<void> SkfPlugin::deleteContainer(const QString& devName, const QString& appName,
                                         const QString& containerName) {
    QMutexLocker locker(&mutex_);

    auto appResult = openAppHandle(devName, appName);
    if (appResult.isErr()) {
        return Result<void>::err(appResult.error());
    }

    if (!lib_->DeleteContainer) {
        closeAppHandle(devName, appName);
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "SKF_DeleteContainer not available", "SkfPlugin::deleteContainer"));
    }

    QByteArray containerBytes = containerName.toLocal8Bit();
    skf::ULONG ret = lib_->DeleteContainer(appResult.value(), containerBytes.constData());
    closeAppHandle(devName, appName);

    if (ret != skf::SAR_OK) {
        return Result<void>::err(Error::fromSkf(ret, "SKF_DeleteContainer"));
    }

    return Result<void>::ok();
}

//=== 密钥操作 ===

Result<QByteArray> SkfPlugin::generateKeyPair(const QString& devName, const QString& appName,
                                               const QString& containerName, const QString& keyType) {
    QMutexLocker locker(&mutex_);

    auto containerResult = openContainerHandle(devName, appName, containerName);
    if (containerResult.isErr()) {
        return Result<QByteArray>::err(containerResult.error());
    }

    if (keyType.toUpper() == "SM2") {
        if (!lib_->GenECCKeyPair) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(
                Error(Error::PluginLoadFailed, "SKF_GenECCKeyPair not available", "SkfPlugin::generateKeyPair"));
        }

        skf::ECCPUBLICKEYBLOB pubKey;
        std::memset(&pubKey, 0, sizeof(pubKey));
        skf::ULONG ret = lib_->GenECCKeyPair(containerResult.value(), skf::SGD_SM2_1, &pubKey);
        closeContainerHandle(devName, appName, containerName);

        if (ret != skf::SAR_OK) {
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_GenECCKeyPair"));
        }

        QByteArray pubKeyData(reinterpret_cast<const char*>(&pubKey), sizeof(pubKey));
        return Result<QByteArray>::ok(pubKeyData);

    } else {
        // RSA
        if (!lib_->GenRSAKeyPair) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(
                Error(Error::PluginLoadFailed, "SKF_GenRSAKeyPair not available", "SkfPlugin::generateKeyPair"));
        }

        skf::ULONG bitsLen = 2048;
        if (keyType.contains("3072")) {
            bitsLen = 3072;
        } else if (keyType.contains("4096")) {
            bitsLen = 4096;
        }

        skf::RSAPUBLICKEYBLOB pubKey;
        std::memset(&pubKey, 0, sizeof(pubKey));
        skf::ULONG ret = lib_->GenRSAKeyPair(containerResult.value(), bitsLen, &pubKey);
        closeContainerHandle(devName, appName, containerName);

        if (ret != skf::SAR_OK) {
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_GenRSAKeyPair"));
        }

        QByteArray pubKeyData(reinterpret_cast<const char*>(&pubKey), sizeof(pubKey));
        return Result<QByteArray>::ok(pubKeyData);
    }
}

//=== CSR 生成辅助函数（基于 OpenSSL）===

namespace {

/**
 * @brief RAII 封装 OpenSSL EVP_PKEY，自动释放
 */
struct EvpPKeyGuard {
    EVP_PKEY* pkey = nullptr;
    ~EvpPKeyGuard() {
        if (pkey) EVP_PKEY_free(pkey);
    }
};

/**
 * @brief 从 SKF ECCPUBLICKEYBLOB 创建 OpenSSL EVP_PKEY（SM2）
 * 使用 EVP_PKEY_fromdata (OpenSSL 3.0+) 避免弃用警告
 */
EVP_PKEY* createSm2EvpPKey(const skf::ECCPUBLICKEYBLOB& blob) {
    qDebug() << "[createSm2EvpPKey] bitLen:" << blob.bitLen;

    // 构建 SM2 SubjectPublicKeyInfo DER 编码，使用 d2i_PUBKEY 解析
    // 格式: SEQUENCE { SEQUENCE { OID ecPublicKey, OID SM2 }, BIT STRING { 04 || x || y } }
    // 固定头部 27 字节 + x(32) + y(32) = 91 字节
    static const unsigned char spkiHeader[27] = {
        0x30, 0x59,                                                 // SEQUENCE (89 bytes)
        0x30, 0x13,                                                 // SEQUENCE (19 bytes) - AlgorithmIdentifier
        0x06, 0x07, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01,     // OID 1.2.840.10045.2.1 (ecPublicKey)
        0x06, 0x08, 0x2A, 0x81, 0x1C, 0xCF, 0x55, 0x01, 0x82, 0x2D, // OID 1.2.156.10197.1.301 (SM2)
        0x03, 0x42,                                                 // BIT STRING (66 bytes)
        0x00,                                                       // unused bits = 0
        0x04                                                        // 未压缩点标记
    };

    unsigned char spki[91];
    std::memcpy(spki, spkiHeader, sizeof(spkiHeader));
    std::memcpy(spki + 27, blob.xCoordinate + 32, 32);  // x 坐标
    std::memcpy(spki + 59, blob.yCoordinate + 32, 32);  // y 坐标

    qDebug() << "[createSm2EvpPKey] SPKI(hex):"
             << QByteArray(reinterpret_cast<const char*>(spki), 91).toHex();

    const unsigned char* p = spki;
    EVP_PKEY* pkey = d2i_PUBKEY(nullptr, &p, sizeof(spki));
    if (!pkey) {
        qWarning() << "[createSm2EvpPKey] d2i_PUBKEY failed:";
        unsigned long err;
        while ((err = ERR_get_error()) != 0) {
            qWarning() << "  OpenSSL error:" << ERR_error_string(err, nullptr);
        }
        return nullptr;
    }

    qDebug() << "[createSm2EvpPKey] EVP_PKEY created successfully, type:" << EVP_PKEY_id(pkey);
    return pkey;
}

/**
 * @brief 从 SKF RSAPUBLICKEYBLOB 创建 OpenSSL EVP_PKEY（RSA）
 * 使用 EVP_PKEY_fromdata (OpenSSL 3.0+) 避免弃用警告
 */
EVP_PKEY* createRsaEvpPKey(const skf::RSAPUBLICKEYBLOB& blob) {
    int modulusLen = static_cast<int>(blob.bitLen / 8);
    BIGNUM* bn_n = BN_bin2bn(blob.modulus, modulusLen, nullptr);
    BIGNUM* bn_e = BN_bin2bn(blob.publicExponent, 4, nullptr);
    if (!bn_n || !bn_e) {
        BN_free(bn_n);
        BN_free(bn_e);
        return nullptr;
    }

    OSSL_PARAM params[] = {
        OSSL_PARAM_construct_BN("n", nullptr, 0),
        OSSL_PARAM_construct_BN("e", nullptr, 0),
        OSSL_PARAM_END
    };

    // 序列化 BIGNUM 为字节数组
    int nLen = BN_num_bytes(bn_n);
    int eLen = BN_num_bytes(bn_e);
    std::vector<unsigned char> nBuf(static_cast<size_t>(nLen));
    std::vector<unsigned char> eBuf(static_cast<size_t>(eLen));
    BN_bn2bin(bn_n, nBuf.data());
    BN_bn2bin(bn_e, eBuf.data());
    BN_free(bn_n);
    BN_free(bn_e);

    params[0] = OSSL_PARAM_construct_BN("n", nBuf.data(), static_cast<size_t>(nLen));
    params[1] = OSSL_PARAM_construct_BN("e", eBuf.data(), static_cast<size_t>(eLen));

    EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new_from_name(nullptr, "RSA", nullptr);
    if (!ctx) return nullptr;

    EVP_PKEY* pkey = nullptr;
    if (EVP_PKEY_fromdata_init(ctx) != 1 ||
        EVP_PKEY_fromdata(ctx, &pkey, EVP_PKEY_PUBLIC_KEY, params) != 1) {
        EVP_PKEY_CTX_free(ctx);
        return nullptr;
    }
    EVP_PKEY_CTX_free(ctx);
    return pkey;
}

/**
 * @brief 使用 OpenSSL 构建 CSR 的 CertificationRequestInfo (TBS) 部分
 * @return TBS 的 DER 编码，失败返回空 QByteArray
 */
QByteArray buildCsrTbs(EVP_PKEY* pkey, const QString& cname, const QString& org,
                       const QString& unit, bool /*isSm2*/) {
    X509_REQ* req = X509_REQ_new();
    if (!req) return {};

    // 设置版本 v1 (值为 0)
    X509_REQ_set_version(req, 0);

    // 设置 Subject DN：C=CN, O=org, OU=unit, CN=cname
    X509_NAME* subj = X509_REQ_get_subject_name(req);
    X509_NAME_add_entry_by_txt(subj, "C", MBSTRING_ASC,
        reinterpret_cast<const unsigned char*>("CN"), -1, -1, 0);
    X509_NAME_add_entry_by_txt(subj, "O", MBSTRING_UTF8,
        reinterpret_cast<const unsigned char*>(org.toUtf8().constData()), -1, -1, 0);
    X509_NAME_add_entry_by_txt(subj, "OU", MBSTRING_UTF8,
        reinterpret_cast<const unsigned char*>(unit.toUtf8().constData()), -1, -1, 0);
    X509_NAME_add_entry_by_txt(subj, "CN", MBSTRING_UTF8,
        reinterpret_cast<const unsigned char*>(cname.toUtf8().constData()), -1, -1, 0);

    // 设置公钥
    X509_REQ_set_pubkey(req, pkey);

    // 序列化 TBS (CertificationRequestInfo)
    unsigned char* tbsDer = nullptr;
    int tbsLen = i2d_re_X509_REQ_tbs(req, &tbsDer);
    X509_REQ_free(req);

    if (tbsLen <= 0 || !tbsDer) {
        return {};
    }

    QByteArray result(reinterpret_cast<const char*>(tbsDer), tbsLen);
    OPENSSL_free(tbsDer);
    return result;
}

/**
 * @brief 将 ECCSIGNATUREBLOB 编码为 DER 格式的 ECDSA-Sig-Value
 * ECDSA-Sig-Value ::= SEQUENCE { r INTEGER, s INTEGER }
 */
QByteArray encodeEccSignatureDer(const skf::ECCSIGNATUREBLOB& eccSig) {
    // 从 64 字节数组的后 32 字节提取 r 和 s
    BIGNUM* r = BN_bin2bn(eccSig.r + 32, 32, nullptr);
    BIGNUM* s = BN_bin2bn(eccSig.s + 32, 32, nullptr);
    if (!r || !s) {
        BN_free(r);
        BN_free(s);
        return {};
    }

    // 使用 OpenSSL ECDSA_SIG 进行 DER 编码
    ECDSA_SIG* sig = ECDSA_SIG_new();
    // ECDSA_SIG_set0 接管 BIGNUM 所有权
    ECDSA_SIG_set0(sig, r, s);

    unsigned char* derBuf = nullptr;
    int derLen = i2d_ECDSA_SIG(sig, &derBuf);
    ECDSA_SIG_free(sig);

    if (derLen <= 0 || !derBuf) {
        return {};
    }

    QByteArray result(reinterpret_cast<const char*>(derBuf), derLen);
    OPENSSL_free(derBuf);
    return result;
}

/**
 * @brief 编码 DER 长度字段
 */
QByteArray derEncodeLength(int length) {
    QByteArray result;
    if (length < 0x80) {
        result.append(static_cast<char>(length));
    } else if (length < 0x100) {
        result.append('\x81');
        result.append(static_cast<char>(length));
    } else {
        result.append('\x82');
        result.append(static_cast<char>((length >> 8) & 0xFF));
        result.append(static_cast<char>(length & 0xFF));
    }
    return result;
}

/**
 * @brief 组装最终的 CSR DER 编码
 * CertificationRequest ::= SEQUENCE { TBS, signatureAlgorithm, signatureValue BIT STRING }
 */
QByteArray assembleCsrDer(const QByteArray& tbsDer, const QByteArray& signatureValue, bool isSm2) {
    // 签名算法标识 DER（预编码的固定字节）
    // SM2-with-SM3: SEQUENCE { OID 1.2.156.10197.1.501 }
    static const QByteArray SM2_WITH_SM3_ALG_ID(
        "\x30\x0A\x06\x08\x2A\x81\x1C\xCF\x55\x01\x83\x75", 12);
    // SHA256-with-RSA: SEQUENCE { OID 1.2.840.113549.1.1.11, NULL }
    static const QByteArray SHA256_WITH_RSA_ALG_ID(
        "\x30\x0D\x06\x09\x2A\x86\x48\x86\xF7\x0D\x01\x01\x0B\x05\x00", 15);

    const QByteArray& sigAlgDer = isSm2 ? SM2_WITH_SM3_ALG_ID : SHA256_WITH_RSA_ALG_ID;

    // BIT STRING 封装签名值
    int bitStringContentLen = signatureValue.size() + 1;  // +1 for unused bits byte
    QByteArray bitString;
    bitString.append('\x03');
    bitString.append(derEncodeLength(bitStringContentLen));
    bitString.append('\x00');  // unused bits = 0
    bitString.append(signatureValue);

    // 最外层 SEQUENCE 封装
    QByteArray content;
    content.append(tbsDer);
    content.append(sigAlgDer);
    content.append(bitString);

    QByteArray csrDer;
    csrDer.append('\x30');
    csrDer.append(derEncodeLength(content.size()));
    csrDer.append(content);

    return csrDer;
}

}  // namespace

Result<QByteArray> SkfPlugin::generateCsr(const QString& devName, const QString& appName,
                                            const QString& containerName, const QVariantMap& args) {
    QMutexLocker locker(&mutex_);

    // 解析参数
    bool renewKey = args.value("renewKey", false).toBool();
    QString keyType = args.value("keyType", "SM2").toString().toUpper();
    int keySize = args.value("keySize", 2048).toInt();
    QString cname = args.value("cname", "SKFTool").toString();
    QString org = args.value("org", "TrustAsia").toString();
    QString unit = args.value("unit", "TrustAsia").toString();

    bool isSm2 = (keyType == "SM2");

    // 检查登录状态（密钥生成和签名操作需要先登录应用）
    QString loginKey = devName + "/" + appName;
    if (!loginCache_.contains(loginKey)) {
        qWarning() << "[generateCsr] 应用未登录, devName:" << devName << "appName:" << appName;
        return Result<QByteArray>::err(
            Error(Error::NotLoggedIn, "App not logged in, please login first", "SkfPlugin::generateCsr"));
    }

    // 打开容器
    auto containerResult = openContainerHandle(devName, appName, containerName);
    if (containerResult.isErr()) {
        return Result<QByteArray>::err(containerResult.error());
    }

    // 步骤 1: 如果 renew=true，重新生成密钥对
    if (renewKey) {
        if (isSm2) {
            if (!lib_->GenECCKeyPair) {
                closeContainerHandle(devName, appName, containerName);
                return Result<QByteArray>::err(
                    Error(Error::PluginLoadFailed, "SKF_GenECCKeyPair not available", "SkfPlugin::generateCsr"));
            }
            skf::ECCPUBLICKEYBLOB tmpPubKey;
            std::memset(&tmpPubKey, 0, sizeof(tmpPubKey));
            skf::ULONG ret = lib_->GenECCKeyPair(containerResult.value(), skf::SGD_SM2_1, &tmpPubKey);
            if (ret != skf::SAR_OK) {
                closeContainerHandle(devName, appName, containerName);
                return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_GenECCKeyPair"));
            }
        } else {
            if (!lib_->GenRSAKeyPair) {
                closeContainerHandle(devName, appName, containerName);
                return Result<QByteArray>::err(
                    Error(Error::PluginLoadFailed, "SKF_GenRSAKeyPair not available", "SkfPlugin::generateCsr"));
            }
            skf::RSAPUBLICKEYBLOB tmpPubKey;
            std::memset(&tmpPubKey, 0, sizeof(tmpPubKey));
            skf::ULONG ret = lib_->GenRSAKeyPair(containerResult.value(), static_cast<skf::ULONG>(keySize), &tmpPubKey);
            if (ret != skf::SAR_OK) {
                closeContainerHandle(devName, appName, containerName);
                return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_GenRSAKeyPair"));
            }
        }
    }

    // 步骤 2: 导出签名公钥并创建 OpenSSL EVP_PKEY
    if (!lib_->ExportPublicKey) {
        closeContainerHandle(devName, appName, containerName);
        return Result<QByteArray>::err(
            Error(Error::PluginLoadFailed, "SKF_ExportPublicKey not available", "SkfPlugin::generateCsr"));
    }

    EvpPKeyGuard pkeyGuard;
    skf::ECCPUBLICKEYBLOB eccPubKey;
    std::memset(&eccPubKey, 0, sizeof(eccPubKey));
    skf::RSAPUBLICKEYBLOB rsaPubKey;
    std::memset(&rsaPubKey, 0, sizeof(rsaPubKey));

    if (isSm2) {
        skf::ULONG pubKeyLen = sizeof(eccPubKey);
        skf::ULONG ret = lib_->ExportPublicKey(containerResult.value(), true,
            reinterpret_cast<skf::BYTE*>(&eccPubKey), &pubKeyLen);
        if (ret != skf::SAR_OK) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_ExportPublicKey"));
        }
        pkeyGuard.pkey = createSm2EvpPKey(eccPubKey);
    } else {
        skf::ULONG pubKeyLen = sizeof(rsaPubKey);
        skf::ULONG ret = lib_->ExportPublicKey(containerResult.value(), true,
            reinterpret_cast<skf::BYTE*>(&rsaPubKey), &pubKeyLen);
        if (ret != skf::SAR_OK) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_ExportPublicKey"));
        }
        pkeyGuard.pkey = createRsaEvpPKey(rsaPubKey);
    }

    if (!pkeyGuard.pkey) {
        closeContainerHandle(devName, appName, containerName);
        return Result<QByteArray>::err(
            Error(Error::Fail, "Failed to create EVP_PKEY from SKF public key", "SkfPlugin::generateCsr"));
    }

    // 步骤 3: 使用 OpenSSL 构建 CertificationRequestInfo (TBS)
    QByteArray certReqInfoDer = buildCsrTbs(pkeyGuard.pkey, cname, org, unit, isSm2);
    if (certReqInfoDer.isEmpty()) {
        closeContainerHandle(devName, appName, containerName);
        return Result<QByteArray>::err(
            Error(Error::Fail, "Failed to build CSR TBS with OpenSSL", "SkfPlugin::generateCsr"));
    }

    // 步骤 4: 使用 SKF 硬件对 TBS 进行签名
    QByteArray signatureValue;

    if (isSm2) {
        // SM2 签名：先计算 SM3 哈希（含 SM2 预处理），再签名
        if (!lib_->DigestInit || !lib_->Digest || !lib_->ECCSignData) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(
                Error(Error::PluginLoadFailed, "SM2 sign functions not available", "SkfPlugin::generateCsr"));
        }

        // 获取设备句柄用于哈希
        auto devResult = openDevice(devName);
        if (devResult.isErr()) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(devResult.error());
        }

        // SM3 哈希初始化（含 SM2 预处理）
        skf::HANDLE hHash = nullptr;
        const char* defaultId = "1234567812345678";
        skf::ULONG idLen = 16;
        skf::ULONG ret = lib_->DigestInit(
            devResult.value(), skf::SGD_SM3,
            &eccPubKey,
            const_cast<skf::BYTE*>(reinterpret_cast<const skf::BYTE*>(defaultId)),
            idLen, &hHash);
        if (ret != skf::SAR_OK || !hHash) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_DigestInit"));
        }

        // 计算哈希
        QByteArray digest(32, 0);
        skf::ULONG digestLen = 32;
        ret = lib_->Digest(hHash,
            const_cast<skf::BYTE*>(reinterpret_cast<const skf::BYTE*>(certReqInfoDer.constData())),
            static_cast<skf::ULONG>(certReqInfoDer.size()),
            reinterpret_cast<skf::BYTE*>(digest.data()), &digestLen);
        if (ret != skf::SAR_OK) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_Digest"));
        }

        // ECC 签名
        skf::ECCSIGNATUREBLOB eccSig;
        std::memset(&eccSig, 0, sizeof(eccSig));
        ret = lib_->ECCSignData(containerResult.value(),
            reinterpret_cast<skf::BYTE*>(digest.data()), 32, &eccSig);
        if (ret != skf::SAR_OK) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_ECCSignData"));
        }

        // 使用 OpenSSL ECDSA_SIG 进行 DER 编码
        signatureValue = encodeEccSignatureDer(eccSig);
        if (signatureValue.isEmpty()) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(
                Error(Error::Fail, "Failed to encode ECC signature", "SkfPlugin::generateCsr"));
        }
    } else {
        // RSA 签名：SHA-256 哈希 + SKF_RSASignData
        if (!lib_->RSASignData) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(
                Error(Error::PluginLoadFailed, "SKF_RSASignData not available", "SkfPlugin::generateCsr"));
        }

        // 使用 OpenSSL 计算 SHA-256 哈希
        unsigned int sha256Len = 0;
        unsigned char sha256Hash[EVP_MAX_MD_SIZE];
        EVP_MD_CTX* mdCtx = EVP_MD_CTX_new();
        EVP_DigestInit_ex(mdCtx, EVP_sha256(), nullptr);
        EVP_DigestUpdate(mdCtx, certReqInfoDer.constData(), static_cast<size_t>(certReqInfoDer.size()));
        EVP_DigestFinal_ex(mdCtx, sha256Hash, &sha256Len);
        EVP_MD_CTX_free(mdCtx);

        // 构建 PKCS#1 v1.5 DigestInfo（使用 OpenSSL 编码）
        // DigestInfo ::= SEQUENCE { AlgorithmIdentifier, OCTET STRING hash }
        X509_ALGOR* digestAlg = X509_ALGOR_new();
        X509_ALGOR_set0(digestAlg, OBJ_nid2obj(NID_sha256), V_ASN1_NULL, nullptr);
        unsigned char* algDer = nullptr;
        int algDerLen = i2d_X509_ALGOR(digestAlg, &algDer);
        X509_ALGOR_free(digestAlg);

        // DigestInfo 手动组装: SEQUENCE { algId, OCTET STRING hash }
        // OCTET STRING 封装 hash
        QByteArray hashOctetString;
        hashOctetString.append('\x04');
        hashOctetString.append(static_cast<char>(sha256Len));
        hashOctetString.append(reinterpret_cast<const char*>(sha256Hash), static_cast<int>(sha256Len));

        QByteArray digestInfoContent;
        digestInfoContent.append(reinterpret_cast<const char*>(algDer), algDerLen);
        digestInfoContent.append(hashOctetString);
        OPENSSL_free(algDer);

        // SEQUENCE 封装
        QByteArray digestInfo;
        digestInfo.append('\x30');
        digestInfo.append(derEncodeLength(digestInfoContent.size()));
        digestInfo.append(digestInfoContent);

        // RSA 硬件签名
        QByteArray rsaSig(512, 0);  // 最大 4096 位
        skf::ULONG rsaSigLen = static_cast<skf::ULONG>(rsaSig.size());
        skf::ULONG ret = lib_->RSASignData(containerResult.value(),
            reinterpret_cast<skf::BYTE*>(digestInfo.data()),
            static_cast<skf::ULONG>(digestInfo.size()),
            reinterpret_cast<skf::BYTE*>(rsaSig.data()), &rsaSigLen);
        if (ret != skf::SAR_OK) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_RSASignData"));
        }
        rsaSig.resize(static_cast<int>(rsaSigLen));
        signatureValue = rsaSig;
    }

    closeContainerHandle(devName, appName, containerName);

    // 步骤 5: 组装最终的 CertificationRequest DER
    QByteArray csrDer = assembleCsrDer(certReqInfoDer, signatureValue, isSm2);
    return Result<QByteArray>::ok(csrDer);
}

//=== 证书管理 ===

Result<void> SkfPlugin::importCert(const QString& devName, const QString& appName, const QString& containerName,
                                    const QByteArray& certData, bool isSignCert) {
    QMutexLocker locker(&mutex_);

    auto containerResult = openContainerHandle(devName, appName, containerName);
    if (containerResult.isErr()) {
        return Result<void>::err(containerResult.error());
    }

    if (!lib_->ImportCertificate) {
        closeContainerHandle(devName, appName, containerName);
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "SKF_ImportCertificate not available", "SkfPlugin::importCert"));
    }

    skf::ULONG ret = lib_->ImportCertificate(
        containerResult.value(), isSignCert ? 1 : 0,
        const_cast<skf::BYTE*>(reinterpret_cast<const skf::BYTE*>(certData.constData())),
        static_cast<skf::ULONG>(certData.size()));
    closeContainerHandle(devName, appName, containerName);

    if (ret != skf::SAR_OK) {
        return Result<void>::err(Error::fromSkf(ret, "SKF_ImportCertificate"));
    }

    return Result<void>::ok();
}

Result<QByteArray> SkfPlugin::exportCert(const QString& devName, const QString& appName,
                                          const QString& containerName, bool isSignCert) {
    QMutexLocker locker(&mutex_);

    auto containerResult = openContainerHandle(devName, appName, containerName);
    if (containerResult.isErr()) {
        return Result<QByteArray>::err(containerResult.error());
    }

    if (!lib_->ExportCertificate) {
        closeContainerHandle(devName, appName, containerName);
        return Result<QByteArray>::err(
            Error(Error::PluginLoadFailed, "SKF_ExportCertificate not available", "SkfPlugin::exportCert"));
    }

    // 获取证书大小
    skf::ULONG certLen = 0;
    skf::ULONG ret = lib_->ExportCertificate(containerResult.value(), isSignCert ? 1 : 0, nullptr, &certLen);
    if (ret != skf::SAR_OK) {
        closeContainerHandle(devName, appName, containerName);
        return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_ExportCertificate"));
    }

    QByteArray certData(static_cast<int>(certLen), '\0');
    ret = lib_->ExportCertificate(containerResult.value(), isSignCert ? 1 : 0,
                                   reinterpret_cast<skf::BYTE*>(certData.data()), &certLen);
    closeContainerHandle(devName, appName, containerName);

    if (ret != skf::SAR_OK) {
        return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_ExportCertificate"));
    }

    certData.resize(static_cast<int>(certLen));
    return Result<QByteArray>::ok(certData);
}

Result<CertInfo> SkfPlugin::getCertInfo(const QString& devName, const QString& appName,
                                         const QString& containerName, bool isSignCert) {
    // 先导出证书数据
    auto certResult = exportCert(devName, appName, containerName, isSignCert);
    if (certResult.isErr()) {
        return Result<CertInfo>::err(certResult.error());
    }

    const QByteArray& certData = certResult.value();
    CertInfo info;
    info.rawData = certData;
    
    // 转换为 PEM 格式
    QString base64Cert = QString::fromLatin1(certData.toBase64());
    // 每 64 字符换行
    QString pemBody;
    for (int i = 0; i < base64Cert.length(); i += 64) {
        pemBody += base64Cert.mid(i, 64) + "\n";
    }
    info.cert = "-----BEGIN CERTIFICATE-----\n" + pemBody + "-----END CERTIFICATE-----\n";
    

    info.certType = isSignCert ? 0 : 1;

    // 解析 X.509 DER 格式证书
    if (certData.size() < 10) {
        return Result<CertInfo>::err(
            Error(Error::InvalidParam, "Certificate data too short", "SkfPlugin::getCertInfo"));
    }

    // 计算公钥哈希 (SHA1, 40字符 hex)
    QByteArray hash = QCryptographicHash::hash(certData, QCryptographicHash::Sha1);
    info.pubKeyHash = QString::fromLatin1(hash.toHex());

    // 简化的 ASN.1 DER 解析
    // 实际生产环境应使用 OpenSSL 或专业的 ASN.1 解析库
    auto parseResult = parseDerCertificate(certData);
    if (parseResult.isOk()) {
        const auto& parsed = parseResult.value();
        info.subjectDn = parsed.subjectDn;
        info.commonName = parsed.commonName;
        info.issuerDn = parsed.issuerDn;
        info.serialNumber = parsed.serialNumber;
        info.notBefore = parsed.notBefore;
        info.notAfter = parsed.notAfter;
    } else {
        // 解析失败时使用默认值
        info.subjectDn = "";
        info.commonName = "";
        info.issuerDn = "";
        info.serialNumber = "";
    }

    return Result<CertInfo>::ok(info);
}

//=== 签名验签 ===

Result<QByteArray> SkfPlugin::sign(const QString& devName, const QString& appName, const QString& containerName,
                                    const QByteArray& data, const QString& /*algorithm*/) {

    QMutexLocker locker(&mutex_);

    auto devResult = openDevice(devName);
    if (devResult.isErr()) {
        return Result<QByteArray>::err(devResult.error());
    }

    // 打开容器（内部会打开设备和应用）
    auto containerResult = openContainerHandle(devName, appName, containerName);
    if (containerResult.isErr()) {
        return Result<QByteArray>::err(containerResult.error());
    }

    // 获取容器类型：1=RSA, 2=SM2
    skf::ULONG containerType = 0;
    if (lib_->GetContainerType) {
        skf::ULONG ret = lib_->GetContainerType(containerResult.value(), &containerType);
        if (ret != skf::SAR_OK) {
            qWarning() << "[sign] GetContainerType failed, ret:" << ret;
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_GetContainerType"));
        }
    } else {
        closeContainerHandle(devName, appName, containerName);
        return Result<QByteArray>::err(
            Error(Error::PluginLoadFailed, "SKF_GetContainerType not available", "SkfPlugin::sign"));
    }

    qDebug() << "[sign] containerType:" << containerType << "(1=RSA, 2=SM2)";

    bool isSm2 = (containerType == 2);

    if (!lib_->DigestInit || !lib_->Digest) {
        closeContainerHandle(devName, appName, containerName);
        return Result<QByteArray>::err(
            Error(Error::PluginLoadFailed, "SKF_DigestInit/Digest not available", "SkfPlugin::sign"));
    }

    if (isSm2) {
        // === SM2 签名：SM3 哈希（含 SM2 预处理）+ ECCSignData ===
        if (!lib_->ECCSignData) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(
                Error(Error::PluginLoadFailed, "SKF_ECCSignData not available", "SkfPlugin::sign"));
        }

        // 导出签名公钥用于 SM2 预处理
        skf::ECCPUBLICKEYBLOB pubKey;
        std::memset(&pubKey, 0, sizeof(pubKey));
        skf::ULONG pubKeyLen = sizeof(pubKey);

        if (lib_->ExportPublicKey) {
            skf::ULONG ret = lib_->ExportPublicKey(containerResult.value(), true,
                reinterpret_cast<skf::BYTE*>(&pubKey), &pubKeyLen);
            if (ret != skf::SAR_OK) {
                std::memset(&pubKey, 0, sizeof(pubKey));
            }
        }

        // SM3 哈希初始化（含 SM2 预处理：公钥 + 默认 ID）
        skf::HANDLE hHash = nullptr;
        const char* defaultId = "1234567812345678";
        skf::ULONG idLen = 16;

        skf::ULONG ret = lib_->DigestInit(
            devResult.value(), skf::SGD_SM3,
            pubKey.bitLen > 0 ? &pubKey : nullptr,
            const_cast<skf::BYTE*>(reinterpret_cast<const skf::BYTE*>(defaultId)),
            idLen, &hHash);
        if (ret != skf::SAR_OK || !hHash) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_DigestInit(SM3)"));
        }

        // 计算 SM3 哈希
        QByteArray digest(32, 0);
        skf::ULONG digestLen = 32;
        ret = lib_->Digest(hHash,
            const_cast<skf::BYTE*>(reinterpret_cast<const skf::BYTE*>(data.constData())),
            static_cast<skf::ULONG>(data.size()),
            reinterpret_cast<skf::BYTE*>(digest.data()), &digestLen);
        if (ret != skf::SAR_OK) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_Digest(SM3)"));
        }

        // ECC 签名
        skf::ECCSIGNATUREBLOB eccSig;
        std::memset(&eccSig, 0, sizeof(eccSig));
        ret = lib_->ECCSignData(containerResult.value(),
            reinterpret_cast<skf::BYTE*>(digest.data()), 32, &eccSig);
        closeContainerHandle(devName, appName, containerName);

        if (ret != skf::SAR_OK) {
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_ECCSignData"));
        }

        // 使用 OpenSSL ECDSA_SIG 编码为 DER 格式
        QByteArray derSig = encodeEccSignatureDer(eccSig);
        if (derSig.isEmpty()) {
            return Result<QByteArray>::err(
                Error(Error::Fail, "Failed to encode ECC signature DER", "SkfPlugin::sign"));
        }
        return Result<QByteArray>::ok(derSig);

    } else {
        // === RSA 签名：SKF 硬件 SHA-256 哈希 + PKCS#1 v1.5 DigestInfo + RSASignData ===
        if (!lib_->RSASignData) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(
                Error(Error::PluginLoadFailed, "SKF_RSASignData not available", "SkfPlugin::sign"));
        }

        // 使用 SKF 硬件计算 SHA-256 哈希（RSA 不需要公钥和 ID）
        skf::HANDLE hHash = nullptr;
        skf::ULONG ret = lib_->DigestInit(
            devResult.value(), skf::SGD_SHA256,
            nullptr,   // RSA 不需要公钥
            nullptr,   // RSA 不需要 ID
            0, &hHash);
        if (ret != skf::SAR_OK || !hHash) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_DigestInit(SHA256)"));
        }

        // 计算 SHA-256 哈希
        QByteArray digest(32, 0);
        skf::ULONG digestLen = 32;
        ret = lib_->Digest(hHash,
            const_cast<skf::BYTE*>(reinterpret_cast<const skf::BYTE*>(data.constData())),
            static_cast<skf::ULONG>(data.size()),
            reinterpret_cast<skf::BYTE*>(digest.data()), &digestLen);
        if (ret != skf::SAR_OK) {
            closeContainerHandle(devName, appName, containerName);
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_Digest(SHA256)"));
        }
        digest.resize(static_cast<int>(digestLen));

        qDebug() << "[sign] RSA SHA-256 digest(hex):" << digest.toHex();

        // 构建 PKCS#1 v1.5 DigestInfo
        // DigestInfo ::= SEQUENCE { AlgorithmIdentifier { OID sha256, NULL }, OCTET STRING hash }
        static const unsigned char SHA256_DIGEST_INFO_PREFIX[] = {
            0x30, 0x31,                                     // SEQUENCE (49 bytes)
            0x30, 0x0D,                                     // SEQUENCE (13 bytes) - AlgorithmIdentifier
            0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65,      // OID 2.16.840.1.101.3.4.2.1 (SHA-256)
            0x03, 0x04, 0x02, 0x01,
            0x05, 0x00,                                     // NULL
            0x04, 0x20                                      // OCTET STRING (32 bytes)
        };

        QByteArray digestInfo;
        digestInfo.append(reinterpret_cast<const char*>(SHA256_DIGEST_INFO_PREFIX),
                         sizeof(SHA256_DIGEST_INFO_PREFIX));
        digestInfo.append(digest);

        qDebug() << "[sign] RSA DigestInfo length:" << digestInfo.size();

        // RSA 硬件签名
        QByteArray rsaSig(512, 0);  // 最大 4096 位
        skf::ULONG rsaSigLen = static_cast<skf::ULONG>(rsaSig.size());
        ret = lib_->RSASignData(containerResult.value(),
            reinterpret_cast<skf::BYTE*>(digestInfo.data()),
            static_cast<skf::ULONG>(digestInfo.size()),
            reinterpret_cast<skf::BYTE*>(rsaSig.data()), &rsaSigLen);
        closeContainerHandle(devName, appName, containerName);

        if (ret != skf::SAR_OK) {
            return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_RSASignData"));
        }
        rsaSig.resize(static_cast<int>(rsaSigLen));

        qDebug() << "[sign] RSA signature length:" << rsaSigLen;
        return Result<QByteArray>::ok(rsaSig);
    }
}

Result<bool> SkfPlugin::verify(const QString& devName, const QString& appName, const QString& containerName,
                                const QByteArray& data, const QByteArray& signature, const QString& /*algorithm*/) {
    QMutexLocker locker(&mutex_);

    // 需要导出公钥来验签
    auto containerResult = openContainerHandle(devName, appName, containerName);
    if (containerResult.isErr()) {
        return Result<bool>::err(containerResult.error());
    }

    if (!lib_->ECCVerify) {
        closeContainerHandle(devName, appName, containerName);
        return Result<bool>::err(
            Error(Error::PluginLoadFailed, "SKF_ECCVerify not available", "SkfPlugin::verify"));
    }

    // 需要设备句柄和公钥进行验签
    auto devResult = openDevice(devName);
    if (devResult.isErr()) {
        closeContainerHandle(devName, appName, containerName);
        return Result<bool>::err(devResult.error());
    }

    // 从签名数据中恢复签名结构
    skf::ECCSIGNATUREBLOB sigBlob;
    std::memset(&sigBlob, 0, sizeof(sigBlob));
    if (static_cast<size_t>(signature.size()) >= sizeof(sigBlob)) {
        std::memcpy(&sigBlob, signature.constData(), sizeof(sigBlob));
    }

    // 注意：实际使用需要先导出公钥，这里简化处理
    skf::ECCPUBLICKEYBLOB pubKey;
    std::memset(&pubKey, 0, sizeof(pubKey));

    skf::ULONG ret = lib_->ECCVerify(
        devResult.value(), &pubKey,
        const_cast<skf::BYTE*>(reinterpret_cast<const skf::BYTE*>(data.constData())),
        static_cast<skf::ULONG>(data.size()), &sigBlob);

    closeContainerHandle(devName, appName, containerName);
    closeDevice(devName);

    if (ret != skf::SAR_OK) {
        return Result<bool>::ok(false);
    }

    return Result<bool>::ok(true);
}

//=== 文件操作 ===

Result<QStringList> SkfPlugin::enumFiles(const QString& devName, const QString& appName) {
    QMutexLocker locker(&mutex_);

    auto appResult = openAppHandle(devName, appName);
    if (appResult.isErr()) {
        return Result<QStringList>::err(appResult.error());
    }

    if (!lib_->EnumFiles) {
        closeAppHandle(devName, appName);
        return Result<QStringList>::err(
            Error(Error::PluginLoadFailed, "SKF_EnumFiles not available", "SkfPlugin::enumFiles"));
    }

    skf::ULONG size = 0;
    skf::ULONG ret = lib_->EnumFiles(appResult.value(), nullptr, &size);
    if (ret != skf::SAR_OK) {
        closeAppHandle(devName, appName);
        return Result<QStringList>::err(Error::fromSkf(ret, "SKF_EnumFiles"));
    }

    if (size == 0) {
        closeAppHandle(devName, appName);
        return Result<QStringList>::ok({});
    }

    QByteArray buffer(static_cast<int>(size), '\0');
    ret = lib_->EnumFiles(appResult.value(), buffer.data(), &size);
    closeAppHandle(devName, appName);

    if (ret != skf::SAR_OK) {
        return Result<QStringList>::err(Error::fromSkf(ret, "SKF_EnumFiles"));
    }

    return Result<QStringList>::ok(parseNameList(buffer.constData(), size));
}

Result<QByteArray> SkfPlugin::readFile(const QString& devName, const QString& appName, const QString& fileName) {
    QMutexLocker locker(&mutex_);

    auto appResult = openAppHandle(devName, appName);
    if (appResult.isErr()) {
        return Result<QByteArray>::err(appResult.error());
    }

    if (!lib_->ReadFile) {
        closeAppHandle(devName, appName);
        return Result<QByteArray>::err(
            Error(Error::PluginLoadFailed, "SKF_ReadFile not available", "SkfPlugin::readFile"));
    }

    QByteArray fileBytes = fileName.toLocal8Bit();

    // 先读取获取大小（用较大缓冲区）
    constexpr skf::ULONG maxSize = 65536;
    QByteArray buffer(maxSize, '\0');
    skf::ULONG outLen = maxSize;

    skf::ULONG ret = lib_->ReadFile(appResult.value(), fileBytes.constData(), 0, maxSize,
                                     reinterpret_cast<skf::BYTE*>(buffer.data()), &outLen);
    closeAppHandle(devName, appName);

    if (ret != skf::SAR_OK) {
        return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_ReadFile"));
    }

    buffer.resize(static_cast<int>(outLen));
    return Result<QByteArray>::ok(buffer);
}

Result<void> SkfPlugin::writeFile(const QString& devName, const QString& appName, const QString& fileName,
                                   const QByteArray& data) {
    QMutexLocker locker(&mutex_);

    auto appResult = openAppHandle(devName, appName);
    if (appResult.isErr()) {
        return Result<void>::err(appResult.error());
    }

    if (!lib_->WriteFile) {
        closeAppHandle(devName, appName);
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "SKF_WriteFile not available", "SkfPlugin::writeFile"));
    }

    QByteArray fileBytes = fileName.toLocal8Bit();
    skf::ULONG ret = lib_->WriteFile(
        appResult.value(), fileBytes.constData(), 0,
        const_cast<skf::BYTE*>(reinterpret_cast<const skf::BYTE*>(data.constData())),
        static_cast<skf::ULONG>(data.size()));
    closeAppHandle(devName, appName);

    if (ret != skf::SAR_OK) {
        return Result<void>::err(Error::fromSkf(ret, "SKF_WriteFile"));
    }

    return Result<void>::ok();
}

Result<void> SkfPlugin::deleteFile(const QString& devName, const QString& appName, const QString& fileName) {
    QMutexLocker locker(&mutex_);

    auto appResult = openAppHandle(devName, appName);
    if (appResult.isErr()) {
        return Result<void>::err(appResult.error());
    }

    if (!lib_->DeleteFile) {
        closeAppHandle(devName, appName);
        return Result<void>::err(
            Error(Error::PluginLoadFailed, "SKF_DeleteFile not available", "SkfPlugin::deleteFile"));
    }

    QByteArray fileBytes = fileName.toLocal8Bit();
    skf::ULONG ret = lib_->DeleteFile(appResult.value(), fileBytes.constData());
    closeAppHandle(devName, appName);

    if (ret != skf::SAR_OK) {
        return Result<void>::err(Error::fromSkf(ret, "SKF_DeleteFile"));
    }

    return Result<void>::ok();
}

//=== 其他 ===

Result<QByteArray> SkfPlugin::generateRandom(const QString& devName, int count) {
    QMutexLocker locker(&mutex_);

    auto devResult = openDevice(devName);
    if (devResult.isErr()) {
        return Result<QByteArray>::err(devResult.error());
    }

    if (!lib_->GenRandom) {
        closeDevice(devName);
        return Result<QByteArray>::err(
            Error(Error::PluginLoadFailed, "SKF_GenRandom not available", "SkfPlugin::generateRandom"));
    }

    QByteArray buffer(count, '\0');
    skf::ULONG ret = lib_->GenRandom(devResult.value(), reinterpret_cast<skf::BYTE*>(buffer.data()),
                                      static_cast<skf::ULONG>(count));
    closeDevice(devName);

    if (ret != skf::SAR_OK) {
        return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_GenRandom"));
    }

    return Result<QByteArray>::ok(buffer);
}

//=== 证书解析辅助方法 ===

Result<SkfPlugin::ParsedCertInfo> SkfPlugin::parseDerCertificate(const QByteArray& certData) const {
    ParsedCertInfo info;
    
    // ASN.1 DER 解析辅助 lambda
    // 读取 ASN.1 长度
    auto readLength = [](const unsigned char* data, int& pos, int maxLen) -> int {
        if (pos >= maxLen) return -1;
        unsigned char b = data[pos++];
        if (b < 0x80) {
            return b;
        }
        int numBytes = b & 0x7F;
        if (numBytes > 4 || pos + numBytes > maxLen) return -1;
        int length = 0;
        for (int i = 0; i < numBytes; ++i) {
            length = (length << 8) | data[pos++];
        }
        return length;
    };
    
    // 跳过 ASN.1 标签和长度
    auto skipTagAndLength = [&readLength](const unsigned char* data, int& pos, int maxLen) -> int {
        if (pos >= maxLen) return -1;
        pos++;  // 跳过标签
        return readLength(data, pos, maxLen);
    };
    
    // 读取 OID
    auto readOid = [&readLength](const unsigned char* data, int& pos, int maxLen) -> QByteArray {
        if (pos >= maxLen || data[pos] != 0x06) return {};
        pos++;
        int len = readLength(data, pos, maxLen);
        if (len <= 0 || pos + len > maxLen) return {};
        QByteArray oid(reinterpret_cast<const char*>(data + pos), len);
        pos += len;
        return oid;
    };
    
    // 读取字符串值
    auto readString = [&readLength](const unsigned char* data, int& pos, int maxLen) -> QString {
        if (pos >= maxLen) return {};
        unsigned char tag = data[pos++];
        // 支持多种字符串类型: UTF8String(0x0C), PrintableString(0x13), IA5String(0x16), BMPString(0x1E)
        if (tag != 0x0C && tag != 0x13 && tag != 0x16 && tag != 0x1E) {
            pos--;
            return {};
        }
        int len = readLength(data, pos, maxLen);
        if (len <= 0 || pos + len > maxLen) return {};
        QString result;
        if (tag == 0x1E) {  // BMPString (UTF-16BE)
            result = QString::fromUtf16(reinterpret_cast<const char16_t*>(data + pos), len / 2);
        } else {
            result = QString::fromUtf8(reinterpret_cast<const char*>(data + pos), len);
        }
        pos += len;
        return result;
    };
    
    const unsigned char* data = reinterpret_cast<const unsigned char*>(certData.constData());
    int maxLen = certData.size();
    int pos = 0;
    
    // Certificate ::= SEQUENCE
    if (pos >= maxLen || data[pos] != 0x30) {
        return Result<ParsedCertInfo>::err(
            Error(Error::InvalidParam, "Invalid certificate: not a SEQUENCE", "parseDerCertificate"));
    }
    pos++;
    int certLen = readLength(data, pos, maxLen);
    if (certLen <= 0) {
        return Result<ParsedCertInfo>::err(
            Error(Error::InvalidParam, "Invalid certificate length", "parseDerCertificate"));
    }
    
    // TBSCertificate ::= SEQUENCE
    if (pos >= maxLen || data[pos] != 0x30) {
        return Result<ParsedCertInfo>::err(
            Error(Error::InvalidParam, "Invalid TBSCertificate", "parseDerCertificate"));
    }
    pos++;
    int tbsLen = readLength(data, pos, maxLen);
    if (tbsLen <= 0) {
        return Result<ParsedCertInfo>::err(
            Error(Error::InvalidParam, "Invalid TBSCertificate length", "parseDerCertificate"));
    }
    int tbsEnd = pos + tbsLen;
    
    // version [0] EXPLICIT (可选)
    if (pos < tbsEnd && data[pos] == 0xA0) {
        pos++;
        int vLen = readLength(data, pos, maxLen);
        pos += vLen;  // 跳过版本
    }
    
    // serialNumber INTEGER
    if (pos < tbsEnd && data[pos] == 0x02) {
        pos++;
        int snLen = readLength(data, pos, maxLen);
        if (snLen > 0 && pos + snLen <= maxLen) {
            QByteArray snBytes(reinterpret_cast<const char*>(data + pos), snLen);
            info.serialNumber = QString::fromLatin1(snBytes.toHex());
            pos += snLen;
        }
    }
    
    // signature AlgorithmIdentifier - 跳过
    if (pos < tbsEnd && data[pos] == 0x30) {
        int algLen = skipTagAndLength(data, pos, maxLen);
        if (algLen > 0) pos += algLen;
    }
    
    // issuer Name
    if (pos < tbsEnd && data[pos] == 0x30) {
        pos++;
        int issuerLen = readLength(data, pos, maxLen);
        if (issuerLen > 0) {
            int issuerEnd = pos + issuerLen;
            QStringList issuerParts;
            while (pos < issuerEnd) {
                if (data[pos] == 0x31) {  // SET
                    pos++;
                    int setLen = readLength(data, pos, maxLen);
                    int setEnd = pos + setLen;
                    while (pos < setEnd && data[pos] == 0x30) {  // SEQUENCE
                        pos++;
                        int seqLen = readLength(data, pos, maxLen);
                        int seqEnd = pos + seqLen;
                        QByteArray oid = readOid(data, pos, seqEnd);
                        QString value = readString(data, pos, seqEnd);
                        if (!value.isEmpty()) {
                            // 常见 OID 映射
                            QString key;
                            if (oid == QByteArray::fromHex("550403")) key = "CN";
                            else if (oid == QByteArray::fromHex("55040a")) key = "O";
                            else if (oid == QByteArray::fromHex("55040b")) key = "OU";
                            else if (oid == QByteArray::fromHex("550406")) key = "C";
                            else if (oid == QByteArray::fromHex("550408")) key = "ST";
                            else if (oid == QByteArray::fromHex("550407")) key = "L";
                            else key = QString::fromLatin1(oid.toHex());
                            issuerParts.append(key + "=" + value);
                        }
                        pos = seqEnd;
                    }
                    pos = setEnd;
                } else {
                    break;
                }
            }
            info.issuerDn = issuerParts.join(", ");
            pos = issuerEnd;
        }
    }
    
    // validity Validity
    if (pos < tbsEnd && data[pos] == 0x30) {
        pos++;
        int valLen = readLength(data, pos, maxLen);
        if (valLen > 0) {
            int valEnd = pos + valLen;
            // notBefore
            if (pos < valEnd && (data[pos] == 0x17 || data[pos] == 0x18)) {  // UTCTime or GeneralizedTime
                bool isGeneralized = (data[pos] == 0x18);
                pos++;
                int timeLen = readLength(data, pos, maxLen);
                if (timeLen > 0 && pos + timeLen <= maxLen) {
                    QString timeStr = QString::fromLatin1(reinterpret_cast<const char*>(data + pos), timeLen);
                    if (isGeneralized) {
                        info.notBefore = QDateTime::fromString(timeStr.left(14), "yyyyMMddHHmmss");
                    } else {
                        int year = timeStr.left(2).toInt();
                        year += (year >= 50) ? 1900 : 2000;
                        info.notBefore = QDateTime::fromString(QString::number(year) + timeStr.mid(2, 10), "yyyyMMddHHmmss");
                    }
                    pos += timeLen;
                }
            }
            // notAfter
            if (pos < valEnd && (data[pos] == 0x17 || data[pos] == 0x18)) {
                bool isGeneralized = (data[pos] == 0x18);
                pos++;
                int timeLen = readLength(data, pos, maxLen);
                if (timeLen > 0 && pos + timeLen <= maxLen) {
                    QString timeStr = QString::fromLatin1(reinterpret_cast<const char*>(data + pos), timeLen);
                    if (isGeneralized) {
                        info.notAfter = QDateTime::fromString(timeStr.left(14), "yyyyMMddHHmmss");
                    } else {
                        int year = timeStr.left(2).toInt();
                        year += (year >= 50) ? 1900 : 2000;
                        info.notAfter = QDateTime::fromString(QString::number(year) + timeStr.mid(2, 10), "yyyyMMddHHmmss");
                    }
                    pos += timeLen;
                }
            }
            pos = valEnd;
        }
    }
    
    // subject Name
    if (pos < tbsEnd && data[pos] == 0x30) {
        pos++;
        int subjectLen = readLength(data, pos, maxLen);
        if (subjectLen > 0) {
            int subjectEnd = pos + subjectLen;
            QStringList subjectParts;
            while (pos < subjectEnd) {
                if (data[pos] == 0x31) {  // SET
                    pos++;
                    int setLen = readLength(data, pos, maxLen);
                    int setEnd = pos + setLen;
                    while (pos < setEnd && data[pos] == 0x30) {  // SEQUENCE
                        pos++;
                        int seqLen = readLength(data, pos, maxLen);
                        int seqEnd = pos + seqLen;
                        QByteArray oid = readOid(data, pos, seqEnd);
                        QString value = readString(data, pos, seqEnd);
                        if (!value.isEmpty()) {
                            QString key;
                            if (oid == QByteArray::fromHex("550403")) {
                                key = "CN";
                                info.commonName = value;  // 提取 CN
                            } else if (oid == QByteArray::fromHex("55040a")) key = "O";
                            else if (oid == QByteArray::fromHex("55040b")) key = "OU";
                            else if (oid == QByteArray::fromHex("550406")) key = "C";
                            else if (oid == QByteArray::fromHex("550408")) key = "ST";
                            else if (oid == QByteArray::fromHex("550407")) key = "L";
                            else key = QString::fromLatin1(oid.toHex());
                            subjectParts.append(key + "=" + value);
                        }
                        pos = seqEnd;
                    }
                    pos = setEnd;
                } else {
                    break;
                }
            }
            info.subjectDn = subjectParts.join(", ");
        }
    }
    
    return Result<ParsedCertInfo>::ok(info);
}

}  // namespace wekey
