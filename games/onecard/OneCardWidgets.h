/*******************************************************************************
 * games/onecard/OneCardWidgets.h                                              *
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

// Painted widgets of the One Card table. They are promoted widgets in
// OneCardTable.ui; cards are drawn with QPainter, no image files needed.

#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QSet>
#include <QTimer>
#include <QVector>
#include <QWidget>

class QPainter;

namespace onecard {

namespace CardPainter {
QColor color(int color);
// Face of a card. dim greys it out, glow draws a highlight around it.
void paintFace(QPainter &p, const QRectF &rect, int cardId, bool dim = false, bool glow = false);
void paintBack(QPainter &p, const QRectF &rect);
QPixmap facePixmap(int cardId, const QSize &size);
}

// Green table cloth behind everything.
class OneCardFelt : public QWidget
{
	Q_OBJECT
public:
	explicit OneCardFelt(QWidget *parent = nullptr);
	// Colour in force, tints the cloth a little.
	void setAccent(int color);
protected:
	void paintEvent(QPaintEvent *) override;
private:
	int mAccent = 4;
};

// The local player's cards, fanned along the bottom.
class HandWidget : public QWidget
{
	Q_OBJECT
public:
	explicit HandWidget(QWidget *parent = nullptr);
	void setCards(const QVector<int> &cards, const QVector<int> &playable, bool active, int justDrawn);
	QSize sizeHint() const override { return QSize(600, 170); }
	QSize minimumSizeHint() const override { return QSize(300, 130); }

signals:
	void cardClicked(int cardId);

protected:
	void paintEvent(QPaintEvent *) override;
	void mouseMoveEvent(QMouseEvent *) override;
	void mousePressEvent(QMouseEvent *) override;
	void leaveEvent(QEvent *) override;
	void resizeEvent(QResizeEvent *) override;

private:
	QRectF cardRect(int index, qreal lift) const;
	int indexAt(const QPoint &pos) const;
	void animate();

	QVector<int> mCards;          // sorted
	QSet<int> mPlayable;
	QVector<qreal> mLift;         // current lift per card, animated
	bool mActive = false;
	int mHover = -1;
	int mJustDrawn = -1;
	QTimer mAnim;
};

// Draw pile, discard pile, colour and direction in the middle of the table.
class PileWidget : public QWidget
{
	Q_OBJECT
public:
	explicit PileWidget(QWidget *parent = nullptr);
	void setState(int topCard, int color, int direction, int drawPile, bool canDraw);
	QSize sizeHint() const override { return QSize(360, 220); }
	QSize minimumSizeHint() const override { return QSize(260, 170); }

signals:
	void drawClicked();

protected:
	void paintEvent(QPaintEvent *) override;
	void mouseMoveEvent(QMouseEvent *) override;
	void mousePressEvent(QMouseEvent *) override;
	void leaveEvent(QEvent *) override;

private:
	QRectF drawRect() const;
	QRectF discardRect() const;

	struct Discard { int card; qreal angle; QPointF offset; };
	QVector<Discard> mDiscards;   // last few, oldest first
	int mColor = 4;
	int mDirection = 1;
	int mDrawPile = 0;
	bool mCanDraw = false;
	bool mHoverDraw = false;
	qreal mSpin = 0;              // direction arrows rotation
	QElapsedTimer mDropClock;     // animation of the newest discard
	QTimer mAnim;
};

// One opponent: name plate, card backs, ONE bubble.
class OpponentWidget : public QWidget
{
	Q_OBJECT
public:
	enum Side { Top, Left, Right };
	explicit OpponentWidget(QWidget *parent = nullptr);
	void setSide(Side side) { mSide = side; update(); }
	void setPlayer(const QString &name, int cards, bool turn, bool calledOne,
	               int score, bool bot, bool connected, bool canCatch);
	void clearPlayer();
	// Round picture shown instead of the initial; null pixmap = initial.
	void setAvatar(const QPixmap &avatar) { mAvatar = avatar; update(); }
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

signals:
	void catchClicked();

protected:
	void paintEvent(QPaintEvent *) override;
	void mousePressEvent(QMouseEvent *) override;

private:
	QRectF plateRect() const;

	Side mSide = Top;
	bool mPresent = false;
	QString mName;
	int mCards = 0;
	bool mTurn = false;
	bool mCalledOne = false;
	int mScore = 0;
	bool mBot = false;
	bool mConnected = true;
	bool mCanCatch = false;
	QPixmap mAvatar;
	QTimer mPulse;
	int mPulsePhase = 0;
};

} // namespace onecard
