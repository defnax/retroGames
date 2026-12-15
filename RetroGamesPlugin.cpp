/*******************************************************************************
 * RetroGamesPlugin.cpp                                                        *
 *                                                                             *
 * Copyright (C) 2026 RetroShare Team <retroshare.project@gmail.com>           *
 *                                                                             *
 * This program is free software: you can redistribute it and/or modify        *
 * it under the terms of the GNU Affero General Public License as              *
 * published by the Free Software Foundation, either version 3 of the          *
 * License, or (at your option) any later version.                             *
 *                                                                             *
 * This program is distributed in the hope that it will be useful,             *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of              *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the                *
 * GNU Affero General Public License for more details.                         *
 *                                                                             *
 * You should have received a copy of the GNU Affero General Public License    *
 * along with this program. If not, see <https://www.gnu.org/licenses/>.       *
 *                                                                             *
 *******************************************************************************/

#include "RetroGamesPlugin.h"

#include "core/GameManager.h"
#include "core/GameModule.h"
#include "core/GameRegistry.h"
#include "core/GameTunnelService.h"
#include "gui/RetroGamesPage.h"

#include <QIcon>
#include <QMessageBox>
#include <QTranslator>
#include <QObject>

#include <cstdlib>

#include <retroshare/rsversion.h>

#include "retrogames_version.h"   // generated from retrogames_version.h.in

#ifdef _WIN32
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <dlfcn.h>
#endif

namespace {
// RetroShare unloads plugins (dlclose / FreeLibrary) in stopPlugins(), while
// the GUI and the network threads are still alive:
//  - the GXS tunnel service keeps calling our RsGxsTunnelClientService (there
//    is no way to unregister it) until its thread is stopped, tens of seconds
//    later;
//  - Qt still holds timers and queued calls whose functors are our code (the
//    5-minute tunnel close, grace timers, ...), destroyed with QApplication.
// Either one jumps into unmapped code once the library is gone: SIGSEGV on
// exit. The process is ending anyway, so the library is simply never unloaded.
void pinPluginModule()
{
#ifdef _WIN32
	HMODULE module = nullptr;
	GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
	                   reinterpret_cast<LPCWSTR>(&pinPluginModule), &module);
#else
	Dl_info info;
	if (dladdr(reinterpret_cast<void *>(&pinPluginModule), &info) && info.dli_fname)
		dlopen(info.dli_fname, RTLD_NOW | RTLD_NOLOAD | RTLD_NODELETE); // handle kept on purpose
#endif
}
}

extern "C" {
	// Entry point used by RetroShare's plugin loader. Keep the C linkage.
	void *RETROSHARE_PLUGIN_provide()
	{
		pinPluginModule();
		static RetroGamesPlugin *plugin = new RetroGamesPlugin();
		return static_cast<void *>(plugin);
	}

	uint32_t RETROSHARE_PLUGIN_revision = abs(atoi(RS_EXTRA_VERSION));
	uint32_t RETROSHARE_PLUGIN_api = RS_PLUGIN_API_VERSION;
}

RetroGamesPlugin::RetroGamesPlugin() = default;

RetroGamesPlugin::~RetroGamesPlugin()
{
	delete mIcon;
}

void RetroGamesPlugin::getPluginVersion(int &major, int &minor, int &build, int &svn_rev) const
{
	// RetroGames' own version (retrogames_version.h.in); svn_rev is the first
	// 7 hex digits of the git commit. RETROSHARE_PLUGIN_revision above stays
	// the RetroShare one: it is the load compatibility check.
	major = RETROGAMES_VERSION_MAJOR;
	minor = RETROGAMES_VERSION_MINOR;
	build = RETROGAMES_VERSION_BUILD;
	svn_rev = RETROGAMES_GIT_REV_NUM;
}

void RetroGamesPlugin::setInterfaces(RsPlugInInterfaces &interfaces)
{
	GameTunnelService::instance().connectToGxsTunnelService(interfaces.mGxsTunnels);
}

void RetroGamesPlugin::stop()
{
	// Leave every table while the network still runs, then make the tunnel
	// client ignore any further callback (GxsTunnel keeps a pointer to it).
	GameManager::shutdown();
	GameTunnelService::instance().shutdown();
}

MainPage *RetroGamesPlugin::qt_page() const
{
	if (!mPage) {
		Q_INIT_RESOURCE(RetroGames_images);
		GameManager::instance(); // start listening for invitations
		mPage = new RetroGamesPage();
	}
	return mPage;
}

QIcon *RetroGamesPlugin::qt_icon() const
{
	if (!mIcon) {
		Q_INIT_RESOURCE(RetroGames_images);
		mIcon = new QIcon(QStringLiteral(":/retrogames/images/retrogames.svg"));
	}
	return mIcon;
}

QDialog *RetroGamesPlugin::qt_about_page() const
{
	static QMessageBox *about = nullptr;
	if (!about) {
		about = new QMessageBox();
		QString text = QObject::tr("<h3>RetroGames</h3>"
		                           "<p>Play card and board games with your contacts over "
		                           "encrypted GXS tunnels. Empty seats are filled with "
		                           "computer players.</p><p>Games:</p><ul>");
		for (const GameModule *m : GameRegistry::instance().modules())
			text += QStringLiteral("<li><b>%1</b> – %2</li>").arg(m->name().toHtmlEscaped(), m->description().toHtmlEscaped());
		text += QStringLiteral("</ul>");
		text += QObject::tr("<p>Version %1.%2.%3 (commit %4)</p>")
		        .arg(RETROGAMES_VERSION_MAJOR).arg(RETROGAMES_VERSION_MINOR)
		        .arg(RETROGAMES_VERSION_BUILD)
		        .arg(RETROGAMES_GIT_REV_NUM, 7, 16, QChar('0'));
		about->setWindowTitle(QObject::tr("About RetroGames"));
		about->setText(text);
		about->setStandardButtons(QMessageBox::Ok);
	}
	return about;
}

QTranslator *RetroGamesPlugin::qt_translator(QApplication *, const QString &languageCode, const QString &externalDir) const
{
	// The texts are written in English.
	if (languageCode.isEmpty() || languageCode == QLatin1String("en"))
		return nullptr;

	// A RetroGames_<language>.qm in RetroShare's translation folder wins over
	// the one built into the plugin (lang/, compiled by lrelease at build time),
	// so translators can try theirs without rebuilding. A file without any
	// translation is not installed.
	auto *translator = new QTranslator();
	if ((translator->load(externalDir + QStringLiteral("/RetroGames_") + languageCode + QStringLiteral(".qm")) && !translator->isEmpty())
	        || (translator->load(QStringLiteral(":/lang/RetroGames_") + languageCode + QStringLiteral(".qm")) && !translator->isEmpty()))
		return translator;
	delete translator;
	return nullptr;
}

std::string RetroGamesPlugin::getShortPluginDescription() const
{
	return "RetroGames: multiplayer card and board games with your contacts (One Card, ...).";
}

std::string RetroGamesPlugin::getPluginName() const
{
	return "RetroGames";
}
