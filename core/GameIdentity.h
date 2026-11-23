/*******************************************************************************
 * core/GameIdentity.h                                                         *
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

#pragma once

#include <QString>
#include <list>

#include <retroshare/rsidentity.h>

namespace GameIdentity {

// Nickname of an identity, or a shortened id while it is not known yet.
inline QString displayName(const RsGxsId &id)
{
	RsIdentityDetails details;
	if (rsIdentity && rsIdentity->getIdDetails(id, details) && !details.mNickname.empty())
		return QString::fromUtf8(details.mNickname.c_str());
	if (rsIdentity && !id.isNull()) rsIdentity->requestIdentity(id);
	return QString::fromStdString(id.toStdString()).left(10) + QStringLiteral("…");
}

inline std::list<RsGxsId> ownIds()
{
	std::list<RsGxsId> ids;
	if (rsIdentity) rsIdentity->getOwnIds(ids);
	return ids;
}

inline RsGxsId fromString(const QString &s)
{
	return RsGxsId(s.toStdString());
}

inline QString toString(const RsGxsId &id)
{
	return QString::fromStdString(id.toStdString());
}

} // namespace GameIdentity
