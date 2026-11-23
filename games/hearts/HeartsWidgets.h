/*******************************************************************************
 * games/hearts/HeartsWidgets.h                                                *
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

// Painted widgets of the Hearts table: French playing cards drawn with
// QPainter (no image files), the hand fan, the trick in the middle and the
// opponents' plates. Promoted widgets in HeartsTable.ui.

#pragma once

#include <QElapsedTimer>
#include <QPair>
#include <QPixmap>
#include <QSet>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include "games/common/PlayingCards.h"

class QPainter;

namespace hearts {

// Card painting and the user's chosen look are shared with the other card games.
namespace Cards = ::playingcards;

class HeartsFelt : public QWidget
{
	Q_OBJECT
public:
	explicit HeartsFelt(QWidget *parent = nullptr);
protected:
	void paintEvent(QPaintEvent *) override;
};

// The local player's hand. In pass mode up to 3 cards can be selected
// (raised); in play mode playable cards can be clicked.
class HeartsHandWidget : public QWidget
{
	Q_OBJECT
public:
	explicit HeartsHandWidget(QWidget *parent = nullptr);
	void setCards(const QVector<int> &cards, const QVector<int> &playable, const QSet<int> &selected,
	              const QSet<int> &received, bool active);
	QSize sizeHint() const override { return QSize(700, 190); }
	QSize minimumSizeHint() const override { return QSize(320, 140); }

signals:
	void cardClicked(int card);

protected:
	void paintEvent(QPaintEvent *) override;
	void mouseMoveEvent(QMouseEvent *) override;
	void mousePressEvent(QMouseEvent *) override;
	void leaveEvent(QEvent *) override;

private:
	QRectF cardRect(int index, qreal lift) const;
	int indexAt(const QPoint &pos) const;
	void animate();

	QVector<int> mCards;
	QSet<int> mPlayable, mSelected, mReceived;
	QVector<qreal> mLift;
	bool mActive = false;
	int mHover = -1;
	QTimer mAnim;
};

// The trick in the middle: each card lies on the side of the player who
// played it. The winner's card glows once the trick is complete.
class TrickWidget : public QWidget
{
	Q_OBJECT
public:
	explicit TrickWidget(QWidget *parent = nullptr);
	void setTrick(const QVector<QPair<int, int>> &trick, int me, int winner);
	QSize sizeHint() const override { return QSize(380, 300); }
	QSize minimumSizeHint() const override { return QSize(260, 220); }

protected:
	void paintEvent(QPaintEvent *) override;

private:
	QVector<QPair<int, int>> mTrick;
	int mMe = 0;
	int mWinner = -1;
	int mNewest = -1;            // card that is still sliding in
	QElapsedTimer mSlide;
	QTimer mAnim;
};

class HeartsOpponent : public QWidget
{
	Q_OBJECT
public:
	enum Side { Top, Left, Right };
	explicit HeartsOpponent(QWidget *parent = nullptr);
	void setSide(Side side) { mSide = side; update(); }
	void setPlayer(const QString &name, const QPixmap &avatar, int cards, int score, int handPoints,
	               bool turn, bool passed, bool bot, bool connected);
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

protected:
	void paintEvent(QPaintEvent *) override;

private:
	Side mSide = Top;
	bool mPresent = false;
	QString mName;
	QPixmap mAvatar;
	int mCards = 0, mScore = 0, mHandPoints = 0;
	bool mTurn = false, mPassed = false, mBot = false, mConnected = true;
	QTimer mPulse;
	int mPulsePhase = 0;
};

} // namespace hearts
