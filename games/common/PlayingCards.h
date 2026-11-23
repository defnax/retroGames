/*******************************************************************************
 * games/common/PlayingCards.h                                                 *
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

// Standard 52-card French deck shared by the card games (Hearts, Rummy...):
// painting of faces and backs, table cloths, the look chosen by the user
// (Appearance dialog) and a few reusable widgets. Games keep their own rules
// and layouts in their own folders.
//
// Card id = suit * 13 + rank; suits Clubs, Diamonds, Spades, Hearts;
// rank 0 = "2" ... 12 = Ace.

#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QPixmap>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>

class QPainter;

namespace playingcards {

enum Suit : int { Clubs = 0, Diamonds = 1, Spades = 2, Hearts = 3 };
constexpr int kDeckSize = 52;
inline int suitOf(int card) { return card / 13; }
inline int rankOf(int card) { return card % 13; }
inline bool validCard(int card) { return card >= 0 && card < kDeckSize; }
QString cardName(int card);   // "10♥"

// Look of the table, chosen in the Appearance dialog and kept in the settings.
struct Style
{
	enum Back { BlueLattice, RedLattice, GreenRings, Sunset, Night, BackCount };
	enum Face { Classic, LargeIndex, FourColor, FaceCount };
	enum Table { GreenFelt, BlueFelt, RedFelt, DarkWood, TableCount };
	int back = BlueLattice;
	int face = Classic;
	int table = GreenFelt;
};
Style &style();
void loadStyle();
void saveStyle();
QString backName(int back);
QString faceName(int face);
QString tableName(int table);
void paintTable(QPainter &p, const QRectF &rect, int table);

QColor suitColor(int suit);
void paintSuit(QPainter &p, const QRectF &rect, int suit, const QColor &color);
void paintFace(QPainter &p, const QRectF &rect, int card, bool dim = false, bool glow = false);
void paintBack(QPainter &p, const QRectF &rect);
void paintBack(QPainter &p, const QRectF &rect, int back);

// Table cloth behind a card game, in the colour chosen by the user.
class CardTableFelt : public QWidget
{
	Q_OBJECT
public:
	explicit CardTableFelt(QWidget *parent = nullptr);
protected:
	void paintEvent(QPaintEvent *) override;
};

// Small preview tile used by the Appearance dialog (promoted in its .ui).
class CardPreview : public QWidget
{
	Q_OBJECT
public:
	enum Kind { BackPreview, FacePreview, TablePreview };
	explicit CardPreview(QWidget *parent = nullptr);
	void setPreview(Kind kind, int value) { mKind = kind; mValue = value; update(); }
	void setSelected(bool selected) { mSelected = selected; update(); }
	QSize sizeHint() const override { return QSize(110, 140); }

signals:
	void clicked();

protected:
	void paintEvent(QPaintEvent *) override;
	void mousePressEvent(QMouseEvent *) override;

private:
	Kind mKind = BackPreview;
	int mValue = 0;
	bool mSelected = false;
};

// A player's hand fanned out. Cards can be selectable (several at once),
// "playable" ones are clickable, others are dimmed while active.
class CardFan : public QWidget
{
	Q_OBJECT
public:
	explicit CardFan(QWidget *parent = nullptr);
	// cards are shown in the given order.
	void setCards(const QVector<int> &cards, const QSet<int> &clickable, const QSet<int> &selected,
	              const QSet<int> &badged, bool active);
	QSize sizeHint() const override { return QSize(720, 190); }
	QSize minimumSizeHint() const override { return QSize(320, 140); }

signals:
	void cardClicked(int card);
	void cardDoubleClicked(int card);

protected:
	void paintEvent(QPaintEvent *) override;
	void mouseMoveEvent(QMouseEvent *) override;
	void mousePressEvent(QMouseEvent *) override;
	void mouseDoubleClickEvent(QMouseEvent *) override;
	void leaveEvent(QEvent *) override;

private:
	QRectF cardRect(int index, qreal lift) const;
	int indexAt(const QPoint &pos) const;
	void animate();

	QVector<int> mCards;
	QSet<int> mClickable, mSelected, mBadged;
	QVector<qreal> mLift;
	bool mActive = false;
	int mHover = -1;
	QTimer mAnim;
};

// An opponent: name plate with avatar and an info line, and face-down cards.
class PlayerPlate : public QWidget
{
	Q_OBJECT
public:
	enum Side { Top, Left, Right };
	explicit PlayerPlate(QWidget *parent = nullptr);
	void setSide(Side side) { mSide = side; updateGeometry(); update(); }
	void setPlayer(const QString &name, const QPixmap &avatar, int cards, const QString &info,
	               bool turn, const QString &badge = QString(), bool connected = true);
	void clearPlayer();
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

protected:
	void paintEvent(QPaintEvent *) override;

private:
	Side mSide = Top;
	bool mPresent = false;
	QString mName, mInfo, mBadge;
	QPixmap mAvatar;
	int mCards = 0;
	bool mTurn = false, mConnected = true;
	QTimer mPulse;
	int mPulsePhase = 0;
};

} // namespace playingcards
