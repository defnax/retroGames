/*******************************************************************************
 * games/rummy/RummyWidgets.h                                                  *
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

// Rummy-specific painted widgets (promoted in RummyTable.ui). Cards, table
// cloth, hand fan and player plates come from games/common/PlayingCards.

#pragma once

#include <QElapsedTimer>
#include <QSet>
#include <QTimer>
#include <QVector>
#include <QWidget>

namespace rummy {

// Deck and discard pile. Click the deck or the pile to draw; while a card is
// selected the pile accepts it as discard.
class RummyPiles : public QWidget
{
	Q_OBJECT
public:
	explicit RummyPiles(QWidget *parent = nullptr);
	void setState(int stock, int top, int discards, bool canDrawStock, bool canDrawDiscard, bool discardTarget);
	QSize sizeHint() const override { return QSize(300, 170); }
	QSize minimumSizeHint() const override { return QSize(220, 130); }

signals:
	void stockClicked();
	void discardClicked();

protected:
	void paintEvent(QPaintEvent *) override;
	void mouseMoveEvent(QMouseEvent *) override;
	void mousePressEvent(QMouseEvent *) override;
	void leaveEvent(QEvent *) override;

private:
	QRectF stockRect() const;
	QRectF discardRect() const;

	int mStock = 0, mTop = -1, mDiscards = 0;
	bool mCanDrawStock = false, mCanDrawDiscard = false, mDiscardTarget = false;
	int mHover = 0; // 1 stock, 2 discard
	QElapsedTimer mDrop;
	QTimer mAnim;
};

// The melds on the table, laid out in rows. Melds the selected card fits on
// glow and can be clicked to lay it off.
class MeldArea : public QWidget
{
	Q_OBJECT
public:
	explicit MeldArea(QWidget *parent = nullptr);
	// owners: seat that put each meld down; ownerNames: one name per seat.
	void setMelds(const QVector<QVector<int>> &melds, const QVector<int> &owners,
	              const QStringList &ownerNames, const QSet<int> &targets);
	QSize sizeHint() const override { return QSize(600, 260); }
	QSize minimumSizeHint() const override { return QSize(300, 140); }

signals:
	void meldClicked(int index);

protected:
	void paintEvent(QPaintEvent *) override;
	void mouseMoveEvent(QMouseEvent *) override;
	void mousePressEvent(QMouseEvent *) override;
	void leaveEvent(QEvent *) override;
	void resizeEvent(QResizeEvent *) override;

private:
	void layoutMelds();
	int meldAt(const QPoint &pos) const;

	QVector<QVector<int>> mMelds;
	QVector<int> mOwners;
	QStringList mOwnerNames;
	QSet<int> mTargets;
	QVector<QRectF> mRects;   // one per meld
	qreal mCardH = 100;
	int mHover = -1;
	int mNewest = -1;
	QElapsedTimer mAppear;
	QTimer mAnim;
};

} // namespace rummy
