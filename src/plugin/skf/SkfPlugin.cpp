/**
 * @file SkfPlugin.cpp
 * @brief SKF 驱动插件实现
 *
 * 实现 IDriverPlugin 接口，封装 SKF 库调用
 */

#include "SkfPlugin.h"

#include <QMutexLocker>
#include <cstring>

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
    QString key = makeKey(devName);

    if (!handles_.contains(key)) {
        return;
    }

    auto& info = handles_[key];
    if (info.devHandle && lib_ && lib_->DisConnectDev) {
        lib_->DisConnectDev(info.devHandle);
    }
    handles_.remove(key);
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
    QString key = makeKey(devName, appName);

    if (!handles_.contains(key)) {
        return;
    }

    auto& info = handles_[key];
    if (info.appHandle && lib_ && lib_->CloseApplication) {
        lib_->CloseApplication(info.appHandle);
    }
    handles_.remove(key);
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

    // 标记已登录
    QString key = makeKey(devName, appName);
    if (handles_.contains(key)) {
        handles_[key].isLoggedIn = true;
    }

    return Result<void>::ok();
}

Result<void> SkfPlugin::closeApp(const QString& devName, const QString& appName) {
    QMutexLocker locker(&mutex_);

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

    // 基本的证书信息（详细解析需要 OpenSSL/crypto 库，暂返回原始数据）
    CertInfo info;
    info.rawData = certResult.value();
    info.isSignCert = isSignCert;

    return Result<CertInfo>::ok(info);
}

//=== 签名验签 ===

Result<QByteArray> SkfPlugin::sign(const QString& devName, const QString& appName, const QString& containerName,
                                    const QByteArray& data, const QString& /*algorithm*/) {
    QMutexLocker locker(&mutex_);

    auto containerResult = openContainerHandle(devName, appName, containerName);
    if (containerResult.isErr()) {
        return Result<QByteArray>::err(containerResult.error());
    }

    if (!lib_->ECCSignData) {
        closeContainerHandle(devName, appName, containerName);
        return Result<QByteArray>::err(
            Error(Error::PluginLoadFailed, "SKF_ECCSignData not available", "SkfPlugin::sign"));
    }

    skf::ECCSIGNATUREBLOB signature;
    std::memset(&signature, 0, sizeof(signature));

    skf::ULONG ret = lib_->ECCSignData(
        containerResult.value(),
        const_cast<skf::BYTE*>(reinterpret_cast<const skf::BYTE*>(data.constData())),
        static_cast<skf::ULONG>(data.size()), &signature);
    closeContainerHandle(devName, appName, containerName);

    if (ret != skf::SAR_OK) {
        return Result<QByteArray>::err(Error::fromSkf(ret, "SKF_ECCSignData"));
    }

    QByteArray sigData(reinterpret_cast<const char*>(&signature), sizeof(signature));
    return Result<QByteArray>::ok(sigData);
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

}  // namespace wekey
