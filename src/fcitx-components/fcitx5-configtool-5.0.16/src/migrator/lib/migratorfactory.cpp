/*
 * SPDX-FileCopyrightText: 2020~2020 CSSlayer <wengxt@gmail.com>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */

#include "migratorfactory.h"
#include "migratorfactory_p.h"
#include "migratorfactoryplugin.h"
#include <QDir>
#include <QFileInfo>
#include <QPluginLoader>
#include <QSet>
#include <QVariant>
#include <QVector>
#include <fcitx-utils/standardpaths.h>

namespace fcitx {

MigratorFactoryPrivate::MigratorFactoryPrivate(MigratorFactory *factory)
    : QObject(factory), q_ptr(factory) {}

MigratorFactoryPrivate::~MigratorFactoryPrivate() {}

void MigratorFactoryPrivate::scan() {
    for (const auto &staticPlugin : QPluginLoader::staticPlugins()) {
        auto metadata = staticPlugin.metaData();
        if (metadata.value("IID") !=
            QLatin1String(FcitxMigratorFactoryInterface_iid)) {
            continue;
        }
        auto pluginMetadata = metadata.value("MetaData").toObject();
        auto addon = metadata.value("addon").toVariant().toString();
        if (auto plugin = qobject_cast<FcitxMigratorFactoryPlugin *>(
                staticPlugin.instance())) {
            plugins_.emplace_back(plugin, addon);
        }
    }

    const auto libraries = StandardPaths::global().locate(
        StandardPathsType::Addon, "qt5",
        [](const auto &path) {
            return QLibrary::isLibrary(QString::fromStdString(path.string()));
        },
        StandardPathsMode::System);
    for (const auto &library : libraries) {
        const auto filePath = QString::fromStdString(library.second.string());
        auto *loader = new QPluginLoader(filePath, this);
        if (loader->metaData().value("IID") !=
            QLatin1String(FcitxMigratorFactoryInterface_iid)) {
            delete loader;
            continue;
        }
        auto metadata = loader->metaData().value("MetaData").toObject();
        auto addon = metadata.value("addon").toVariant().toString();
        if (auto plugin = qobject_cast<FcitxMigratorFactoryPlugin *>(
                loader->instance())) {
            plugins_.emplace_back(plugin, addon);
        } else {
            delete loader;
        }
    }
}

MigratorFactory::MigratorFactory(QObject *parent)
    : QObject(parent), d_ptr(new MigratorFactoryPrivate(this)) {
    Q_D(MigratorFactory);
    d->scan();
}

MigratorFactory::~MigratorFactory() {}

std::vector<std::unique_ptr<Migrator>>
MigratorFactory::list(const QSet<QString> &addons) const {
    Q_D(const MigratorFactory);
    std::vector<std::unique_ptr<Migrator>> result;
    for (const auto &[plugin, addon] : d->plugins_) {
        if (addon.isEmpty() || addons.contains(addon)) {
            if (auto migrator = plugin->create()) {
                result.emplace_back(migrator);
            }
        }
    }
    return result;
}

} // namespace fcitx
