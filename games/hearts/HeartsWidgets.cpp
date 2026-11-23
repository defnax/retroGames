/*******************************************************************************
 * games/hearts/HeartsWidgets.cpp                                              *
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

#include "HeartsWidgets.h"
#include "HeartsEngine.h"


#include <QCursor>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <algorithm>

namespace hearts {

/* ======================================================================== */
/* Felt                                                                      */

HeartsFelt::HeartsFelt(QWidget *parent) : QWidget(parent)
{
	setAttribute(Qt::WA_OpaquePaintEvent);
}

void HeartsFelt::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	Cards::paintTable(p, rect(), Cards::style().table);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(QPen(QColor(255, 255, 255, 26), 2));
	p.setBrush(Qt::NoBrush);
	const QRectF r = rect();
	p.drawRoundedRect(r.adjusted(r.width() * 0.04, r.height() * 0.05, -r.width() * 0.04, -r.height() * 0.05),
	                  r.height() * 0.18, r.height() * 0.18);
}

/* ======================================================================== */
/* Hand                                                                      */

namespace { constexpr qreal kLiftMax = 28; }

HeartsHandWidget::HeartsHandWidget(QWidget *parent) : QWidget(parent)
{
	setMouseTracking(true);
	mAnim.setInterval(16);
	connect(&mAnim, &QTimer::timeout, this, &HeartsHandWidget::animate);
}

void HeartsHandWidget::setCards(const QVector<int> &cards, const QVector<int> &playable, const QSet<int> &selected,
                                const QSet<int> &received, bool active)
{
	QVector<int> sorted = cards;
	std::sort(sorted.begin(), sorted.end()); // clubs, diamonds, spades, hearts; low to high
	QVector<qreal> lift(sorted.size(), 0);
	for (int i = 0; i < sorted.size(); ++i) {
		const int old = mCards.indexOf(sorted[i]);
		if (old >= 0 && old < mLift.size()) lift[i] = mLift[old];
	}
	mCards = sorted;
	mLift = lift;
	mPlayable.clear();
	for (int c : playable) mPlayable.insert(c);
	mSelected = selected;
	mReceived = received;
	mActive = active;
	mHover = indexAt(mapFromGlobal(QCursor::pos()));
	mAnim.start();
	update();
}

QRectF HeartsHandWidget::cardRect(int index, qreal lift) const
{
	const qreal h = std::min<qreal>(height() - kLiftMax - 8, 175);
	const qreal w = h * 0.7;
	const int n = mCards.size();
	const qreal step = n > 1 ? std::min<qreal>(w * 0.62, (width() - 20 - w) / (n - 1)) : 0;
	const qreal total = w + step * std::max(0, n - 1);
	return QRectF((width() - total) / 2 + index * step, kLiftMax + 4 - lift, w, h);
}

int HeartsHandWidget::indexAt(const QPoint &pos) const
{
	for (int i = mCards.size() - 1; i >= 0; --i) {
		QRectF r = cardRect(i, mLift.value(i));
		r.setBottom(height());
		if (r.contains(pos)) return i;
	}
	return -1;
}

void HeartsHandWidget::animate()
{
	bool moving = false;
	for (int i = 0; i < mCards.size(); ++i) {
		const int c = mCards[i];
		qreal target = 0;
		if (mSelected.contains(c)) target = kLiftMax;
		else if (mActive && mPlayable.contains(c)) target = (i == mHover) ? 18 : 5;
		qreal &l = mLift[i];
		if (std::abs(target - l) > 0.4) { l += (target - l) * 0.3; moving = true; }
		else l = target;
	}
	update();
	if (!moving) mAnim.stop();
}

void HeartsHandWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	for (int i = 0; i < mCards.size(); ++i) {
		const int c = mCards[i];
		const QRectF r = cardRect(i, mLift.value(i));
		const bool playable = mPlayable.contains(c);
		Cards::paintFace(p, r, c, mActive && !playable, mSelected.contains(c) || (mActive && playable && i == mHover));
		if (mReceived.contains(c)) {
			// Badge on cards just received from the pass.
			const QRectF badge(r.right() - r.width() * 0.34, r.top() + r.height() * 0.42, r.width() * 0.3, r.width() * 0.16);
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(0xff, 0xc9, 0x3c));
			p.drawRoundedRect(badge, badge.height() / 2, badge.height() / 2);
			QFont f = font();
			f.setBold(true);
			f.setPixelSize(std::max(7, int(badge.height() * 0.7)));
			p.setFont(f);
			p.setPen(QColor(0x3a, 0x2a, 0x00));
			p.drawText(badge, Qt::AlignCenter, tr("NEW"));
		}
	}
}

void HeartsHandWidget::mouseMoveEvent(QMouseEvent *e)
{
	const int idx = indexAt(e->pos());
	if (idx == mHover) return;
	mHover = idx;
	setCursor(idx >= 0 && mActive && mPlayable.contains(mCards[idx]) ? Qt::PointingHandCursor : Qt::ArrowCursor);
	mAnim.start();
}

void HeartsHandWidget::mousePressEvent(QMouseEvent *e)
{
	if (e->button() != Qt::LeftButton) return;
	const int idx = indexAt(e->pos());
	if (idx >= 0 && mActive && mPlayable.contains(mCards[idx])) emit cardClicked(mCards[idx]);
}

void HeartsHandWidget::leaveEvent(QEvent *)
{
	mHover = -1;
	mAnim.start();
}

/* ======================================================================== */
/* Trick                                                                     */

TrickWidget::TrickWidget(QWidget *parent) : QWidget(parent)
{
	mAnim.setInterval(16);
	connect(&mAnim, &QTimer::timeout, this, [this] {
		update();
		if (mSlide.elapsed() > 260) mAnim.stop();
	});
	mSlide.start();
}

void TrickWidget::setTrick(const QVector<QPair<int, int>> &trick, int me, int winner)
{
	const int before = mTrick.size();
	const bool grew = trick.size() > before && (before == 0 || (trick.size() > 0 && trick.first() == mTrick.first()));
	mNewest = grew ? trick.last().second : -1;
	mTrick = trick;
	mMe = me;
	mWinner = winner;
	if (grew) { mSlide.restart(); mAnim.start(); }
	update();
}

void TrickWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	const qreal ch = std::min<qreal>(height() * 0.46, 150), cw = ch * 0.7;
	const QPointF c = rect().center();
	// Relative position: 0 me (bottom), 1 left, 2 across (top), 3 right.
	const QPointF offset[4] = { {0, ch * 0.42}, {-cw * 0.95, 0}, {0, -ch * 0.42}, {cw * 0.95, 0} };
	const qreal angle[4] = { -4, 6, 3, -6 };
	for (const auto &sc : mTrick) {
		const int rel = (sc.first - mMe + kPlayers) % kPlayers;
		QPointF pos = c + offset[rel];
		qreal opacity = 1;
		if (sc.second == mNewest) {
			const qreal t = std::min<qreal>(1.0, mSlide.elapsed() / 240.0);
			const qreal ease = 1 - (1 - t) * (1 - t);
			pos = c + offset[rel] * (2.6 - 1.6 * ease);
			opacity = 0.3 + 0.7 * ease;
		}
		p.save();
		p.setOpacity(opacity);
		p.translate(pos);
		p.rotate(angle[rel]);
		Cards::paintFace(p, QRectF(-cw / 2, -ch / 2, cw, ch), sc.second, false, sc.first == mWinner);
		p.restore();
	}
}

/* ======================================================================== */
/* Opponent                                                                  */

HeartsOpponent::HeartsOpponent(QWidget *parent) : QWidget(parent)
{
	mPulse.setInterval(50);
	connect(&mPulse, &QTimer::timeout, this, [this] { ++mPulsePhase; update(); });
}

QSize HeartsOpponent::sizeHint() const { return mSide == Top ? QSize(420, 160) : QSize(190, 320); }
QSize HeartsOpponent::minimumSizeHint() const { return mSide == Top ? QSize(260, 130) : QSize(150, 230); }

void HeartsOpponent::setPlayer(const QString &name, const QPixmap &avatar, int cards, int score, int handPoints,
                               bool turn, bool passed, bool bot, bool connected)
{
	mPresent = true;
	mName = name;
	mAvatar = avatar;
	mCards = cards;
	mScore = score;
	mHandPoints = handPoints;
	mTurn = turn;
	mPassed = passed;
	mBot = bot;
	mConnected = connected;
	if (turn) mPulse.start(); else mPulse.stop();
	update();
}

void HeartsOpponent::paintEvent(QPaintEvent *)
{
	if (!mPresent) return;
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	if (!mConnected) p.setOpacity(0.5);
	const qreal pulse = 0.5 + 0.5 * std::sin(mPulsePhase * 0.2);
	const qreal pw = std::min<qreal>(width() - 8, 220);
	const QRectF plate((width() - pw) / 2, 4, pw, 54);

	// Face-down cards
	const int shown = std::min(mCards, kHandSize);
	if (mSide == Top) {
		const qreal h = std::min<qreal>(height() - plate.bottom() - 10, 90), w = h * 0.7;
		const qreal step = shown > 1 ? std::min<qreal>(w * 0.35, (width() - 20 - w) / (shown - 1)) : 0;
		qreal x = (width() - (w + step * std::max(0, shown - 1))) / 2;
		for (int i = 0; i < shown; ++i, x += step) Cards::paintBack(p, QRectF(x, plate.bottom() + 6, w, h));
	} else {
		const qreal cw = std::min<qreal>(width() * 0.44, 70), ch = cw * 0.7;
		const qreal top = plate.bottom() + 10;
		const qreal step = shown > 1 ? std::min<qreal>(ch * 0.4, (height() - top - 10 - ch) / (shown - 1)) : 0;
		for (int i = 0; i < shown; ++i) {
			p.save();
			p.translate(width() / 2.0, top + ch / 2 + i * step);
			p.rotate(mSide == Left ? 90 : -90);
			Cards::paintBack(p, QRectF(-ch / 2, -cw / 2, ch, cw));
			p.restore();
		}
	}

	// Plate
	p.setPen(QPen(mTurn ? QColor(255, 215, 70, int(160 + 95 * pulse)) : QColor(255, 255, 255, 50), mTurn ? 3 : 1));
	p.setBrush(QColor(10, 15, 20, 200));
	p.drawRoundedRect(plate, 12, 12);
	const QRectF av(plate.left() + 8, plate.top() + 7, 40, 40);
	if (!mAvatar.isNull()) p.drawPixmap(av.toRect(), mAvatar);
	p.setPen(QPen(QColor(255, 255, 255, 150), 1.5));
	p.setBrush(Qt::NoBrush);
	p.drawEllipse(av);

	const QRectF text(av.right() + 8, plate.top() + 6, plate.right() - av.right() - 14, 20);
	QFont f = font();
	f.setBold(true);
	f.setPixelSize(13);
	p.setFont(f);
	p.setPen(Qt::white);
	p.drawText(text, Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(mName, Qt::ElideRight, int(text.width())));
	f.setBold(false);
	f.setPixelSize(11);
	p.setFont(f);
	p.setPen(QColor(220, 228, 224));
	QString info = tr("%1 pts").arg(mScore);
	if (mHandPoints > 0) info += QStringLiteral("  ·  ") + tr("+%1 this hand").arg(mHandPoints);
	if (mBot) info += QStringLiteral("  ·  ") + tr("bot");
	if (!mConnected) info += QStringLiteral("  ·  ") + tr("offline");
	p.drawText(text.translated(0, 21), Qt::AlignLeft | Qt::AlignVCenter, info);

	if (mPassed) {
		const QRectF badge(plate.right() - 64, plate.bottom() - 8, 64, 22);
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(0x2f, 0xa8, 0x4f));
		p.drawRoundedRect(badge, 11, 11);
		f.setBold(true);
		p.setFont(f);
		p.setPen(Qt::white);
		p.drawText(badge, Qt::AlignCenter, tr("✓ passed"));
	}
}

} // namespace hearts
