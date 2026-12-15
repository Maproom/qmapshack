/**********************************************************************************************
    Copyright (C) 2026 Oliver Eichler <oliver.eichler@gmx.de>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.

**********************************************************************************************/

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QSignalSpy>
#include <QTest>
#include <QToolTip>
#include <QWheelEvent>
#include <cmath>

#include "plot/CPlotWidget.h"

using YSide = CPlotData::YSide;

namespace {
/** A line from (0, 0) to (1000, 100) */
CPlotData lineData() {
  CPlotData data;
  CPlotData::series_t series;
  series.points << QPointF(0, 0) << QPointF(1000, 100);
  data.addSeries(series);
  return data;
}

qreal rangeOf(const CPlotData::extent_t& extent) { return extent.max - extent.min; }

void sendMouse(QWidget& w, QEvent::Type type, const QPointF& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
  QMouseEvent e(type, pos, w.mapToGlobal(pos), button, buttons, Qt::NoModifier);
  QApplication::sendEvent(&w, &e);
}

void sendWheel(QWidget& w, const QPointF& pos, const QPoint& angle, Qt::KeyboardModifiers modifiers) {
  QWheelEvent e(pos, w.mapToGlobal(pos), QPoint(), angle, Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
  QApplication::sendEvent(&w, &e);
}
}  // namespace

class test_CPlotWidget : public QObject {
  Q_OBJECT

 private slots:
  void init();
  void cleanup();

  void hover();
  void hoverOutside();
  void leave();
  void hoverText();
  void hoverTextNotAfterClick();
  void click();
  void clickOutsideGraph();
  void dragAtExtent();
  void dragPans();
  void dragStopsAtEdge();
  void wheel_data();
  void wheel();
  void wheelDeltaSize();
  void wheelFlipped();
  void zoomOutStopsAtExtent();
  void resetZoom();
  void focusKeepsZoom();
  void focusOverCachedGraph();
  void focusOfPointsAtSameX();
  void setDataResetsZoom();
  void paints();
  void pxOfIsInverse();
  void overlay();
  void highlight();
  void yRange();
  void viewChangedByUser();
  void setXView();
  void setXViewKeptInExtent();
  void setXViewWiderThanExtent();

 private:
  CPlotWidget* widget = nullptr;
  /** The middle of the graph area */
  QPointF center() const;
  /** @brief A left drag from the center by @p offset */
  void drag(const QPointF& offset);
  /** @brief A wheel event with @p modifiers held as keys, which the widget reads from the application */
  void wheelWith(const QPoint& angle, Qt::KeyboardModifiers modifiers, const QPointF& pos = QPointF(200, 150));
};

void test_CPlotWidget::init() {
  widget = new CPlotWidget(nullptr);
  widget->setStyle(CPlotStyle::normal(QFont()));
  widget->setData(lineData());
  widget->resize(400, 300);
  widget->show();
  QVERIFY(QTest::qWaitForWindowExposed(widget));
}

void test_CPlotWidget::cleanup() {
  delete widget;
  widget = nullptr;
}

QPointF test_CPlotWidget::center() const { return QPointF(200, 150); }

void test_CPlotWidget::wheelWith(const QPoint& angle, Qt::KeyboardModifiers modifiers, const QPointF& pos) {
  const QList<QPair<Qt::KeyboardModifier, Qt::Key>> keys = {
      {Qt::ControlModifier, Qt::Key_Control}, {Qt::AltModifier, Qt::Key_Alt}, {Qt::ShiftModifier, Qt::Key_Shift}};
  Qt::KeyboardModifiers held;
  for (const auto& [modifier, key] : keys) {
    if (modifiers.testFlag(modifier)) {
      held |= modifier;
      QTest::keyPress(widget->windowHandle(), key, held);
    }
  }
  QCOMPARE(QApplication::keyboardModifiers(), modifiers);

  sendWheel(*widget, pos, angle, modifiers);

  for (const auto& [modifier, key] : keys) {
    if (modifiers.testFlag(modifier)) {
      held &= ~modifier;
      QTest::keyRelease(widget->windowHandle(), key, held);
    }
  }
}

void test_CPlotWidget::hover() {
  QSignalSpy spy(widget, &CPlotWidget::sigHover);
  sendMouse(*widget, QEvent::MouseMove, center(), Qt::NoButton, Qt::NoButton);
  QCOMPARE(spy.count(), 1);
  const qreal x = spy.takeFirst().at(0).toReal();
  QCOMPARE(x, widget->xAt(center().x()));
  QVERIFY(x > 0 && x < 1000);
}

void test_CPlotWidget::hoverOutside() {
  QSignalSpy spy(widget, &CPlotWidget::sigHover);
  // above the graph area: no x
  sendMouse(*widget, QEvent::MouseMove, QPointF(200, 1), Qt::NoButton, Qt::NoButton);
  // left of the graph area, within its height: clamped to the first x
  sendMouse(*widget, QEvent::MouseMove, QPointF(1, 150), Qt::NoButton, Qt::NoButton);
  QCOMPARE(spy.count(), 2);
  QCOMPARE(spy.at(0).at(0).toReal(), NOFLOAT);
  QCOMPARE(spy.at(1).at(0).toReal(), 0.0);
}

void test_CPlotWidget::leave() {
  QSignalSpy spy(widget, &CPlotWidget::sigHover);
  QEvent e(QEvent::Leave);
  QApplication::sendEvent(widget, &e);
  QCOMPARE(spy.count(), 1);
  QCOMPARE(spy.at(0).at(0).toReal(), NOFLOAT);
}

void test_CPlotWidget::hoverText() {
  const QPointF pos = center();
  sendMouse(*widget, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton);
  QTest::qWait(1000);
  QVERIFY(!QToolTip::isVisible());

  widget->setHoverText("values");
  sendMouse(*widget, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton);
  QVERIFY(!QToolTip::isVisible());
  QTRY_VERIFY(QToolTip::isVisible());
  QCOMPARE(QToolTip::text(), QString("values"));

  // a move closes it
  sendMouse(*widget, QEvent::MouseMove, pos + QPointF(20, 0), Qt::NoButton, Qt::NoButton);
  QTRY_VERIFY_WITH_TIMEOUT(!QToolTip::isVisible(), 600);

  // none outside the graph area
  sendMouse(*widget, QEvent::MouseMove, QPointF(pos.x(), 1), Qt::NoButton, Qt::NoButton);
  QTest::qWait(1000);
  QVERIFY(!QToolTip::isVisible());
}

void test_CPlotWidget::hoverTextNotAfterClick() {
  widget->setHoverText("values");
  sendMouse(*widget, QEvent::MouseMove, center(), Qt::NoButton, Qt::NoButton);
  sendMouse(*widget, QEvent::MouseButtonPress, center(), Qt::LeftButton, Qt::LeftButton);
  sendMouse(*widget, QEvent::MouseButtonRelease, center(), Qt::LeftButton, Qt::NoButton);
  QTest::qWait(1000);
  QVERIFY(!QToolTip::isVisible());
}

void test_CPlotWidget::click() {
  QSignalSpy spy(widget, &CPlotWidget::sigClicked);
  sendMouse(*widget, QEvent::MouseButtonPress, center(), Qt::LeftButton, Qt::LeftButton);
  sendMouse(*widget, QEvent::MouseButtonRelease, center(), Qt::LeftButton, Qt::NoButton);
  QCOMPARE(spy.count(), 1);
  QCOMPARE(spy.at(0).at(0).toReal(), widget->xAt(center().x()));
  QCOMPARE(spy.at(0).at(1).toPoint(), center().toPoint());
}

void test_CPlotWidget::clickOutsideGraph() {
  QSignalSpy spy(widget, &CPlotWidget::sigClicked);
  const QPointF corner(1, 1);
  sendMouse(*widget, QEvent::MouseButtonPress, corner, Qt::LeftButton, Qt::LeftButton);
  sendMouse(*widget, QEvent::MouseButtonRelease, corner, Qt::LeftButton, Qt::NoButton);
  QCOMPARE(spy.count(), 1);
  QCOMPARE(spy.at(0).at(0).toReal(), NOFLOAT);
}

void test_CPlotWidget::drag(const QPointF& offset) {
  sendMouse(*widget, QEvent::MouseButtonPress, center(), Qt::LeftButton, Qt::LeftButton);
  sendMouse(*widget, QEvent::MouseMove, center() + offset, Qt::NoButton, Qt::LeftButton);
  sendMouse(*widget, QEvent::MouseButtonRelease, center() + offset, Qt::LeftButton, Qt::NoButton);
}

// no pan at the data's extent
void test_CPlotWidget::dragAtExtent() {
  QSignalSpy spyClick(widget, &CPlotWidget::sigClicked);
  drag(QPointF(50, 20));
  drag(QPointF(-50, -20));

  QCOMPARE(spyClick.count(), 0);
  QCOMPARE(widget->xView().min, 0.0);
  QCOMPARE(widget->xView().max, 1000.0);
  QCOMPARE(widget->yView(YSide::eLeft).min, 0.0);
  QCOMPARE(widget->yView(YSide::eLeft).max, 100.0);
}

void test_CPlotWidget::dragPans() {
  for (qint32 i = 0; i < 5; i++) {
    wheelWith(QPoint(0, 120), Qt::NoModifier);
  }
  const CPlotData::extent_t x0 = widget->xView();
  const CPlotData::extent_t y0 = widget->yView(YSide::eLeft);

  drag(QPointF(5, 5));

  const CPlotData::extent_t x1 = widget->xView();
  const CPlotData::extent_t y1 = widget->yView(YSide::eLeft);
  // drag right shows smaller x, drag down shows larger y; the ranges stay
  QVERIFY(x1.min < x0.min);
  QVERIFY(y1.min > y0.min);
  QVERIFY(qFuzzyCompare(rangeOf(x1), rangeOf(x0)));
  QVERIFY(qFuzzyCompare(rangeOf(y1), rangeOf(y0)));
}

// a zoomed view stops at the data's edges
void test_CPlotWidget::dragStopsAtEdge() {
  for (qint32 i = 0; i < 5; i++) {
    wheelWith(QPoint(0, 120), Qt::NoModifier);
  }
  const qreal x0 = rangeOf(widget->xView());
  const qreal y0 = rangeOf(widget->yView(YSide::eLeft));

  // right and up: the first x and the lowest y
  drag(QPointF(1000, -1000));
  QCOMPARE(widget->xView().min, 0.0);
  QCOMPARE(widget->yView(YSide::eLeft).min, 0.0);

  // left and down: the last x and the highest y
  drag(QPointF(-1000, 1000));
  QCOMPARE(widget->xView().max, 1000.0);
  QCOMPARE(widget->yView(YSide::eLeft).max, 100.0);

  QCOMPARE(rangeOf(widget->xView()), x0);
  QCOMPARE(rangeOf(widget->yView(YSide::eLeft)), y0);
}

void test_CPlotWidget::wheel_data() {
  QTest::addColumn<int>("modifiers");
  QTest::addColumn<QPoint>("angle");
  QTest::addColumn<bool>("zoomX");
  QTest::addColumn<bool>("zoomY");

  QTest::newRow("none") << int(Qt::NoModifier) << QPoint(0, 120) << true << true;
  QTest::newRow("ctrl") << int(Qt::ControlModifier) << QPoint(0, 120) << false << true;
  QTest::newRow("alt") << int(Qt::AltModifier) << QPoint(120, 0) << true << false;
  // with Alt only the wheel's x counts: 0 zooms out, which the full extent refuses
  QTest::newRow("alt, vertical wheel") << int(Qt::AltModifier) << QPoint(0, 120) << false << false;
  QTest::newRow("shift") << int(Qt::ShiftModifier) << QPoint(0, 120) << false << false;
}

void test_CPlotWidget::wheel() {
  QFETCH(int, modifiers);
  QFETCH(QPoint, angle);
  QFETCH(bool, zoomX);
  QFETCH(bool, zoomY);

  const qreal x0 = rangeOf(widget->xView());
  const qreal y0 = rangeOf(widget->yView(YSide::eLeft));
  wheelWith(angle, Qt::KeyboardModifiers(modifiers));

  QCOMPARE(rangeOf(widget->xView()), zoomX ? x0 / 1.1 : x0);
  QCOMPARE(rangeOf(widget->yView(YSide::eLeft)), zoomY ? y0 / 1.1 : y0);
}

// one step per event, whatever the delta's size; 0 zooms out
void test_CPlotWidget::wheelDeltaSize() {
  const qreal x0 = rangeOf(widget->xView());
  wheelWith(QPoint(0, 30), Qt::NoModifier);
  QCOMPARE(rangeOf(widget->xView()), x0 / 1.1);
  wheelWith(QPoint(0, 480), Qt::NoModifier);
  QCOMPARE(rangeOf(widget->xView()), x0 / 1.1 / 1.1);
  wheelWith(QPoint(0, 0), Qt::NoModifier);
  QCOMPARE(rangeOf(widget->xView()), x0 / 1.1);
}

void test_CPlotWidget::wheelFlipped() {
  widget->setFlipWheel(true);
  const qreal x0 = rangeOf(widget->xView());
  wheelWith(QPoint(0, -120), Qt::NoModifier);
  QCOMPARE(rangeOf(widget->xView()), x0 / 1.1);
}

// zooming out stops at the data's extent and keeps the view inside it
void test_CPlotWidget::zoomOutStopsAtExtent() {
  wheelWith(QPoint(0, -120), Qt::NoModifier);
  QVERIFY(!widget->isZoomed());

  for (qint32 i = 0; i < 5; i++) {
    wheelWith(QPoint(0, 120), Qt::NoModifier, center());
  }
  for (qint32 i = 0; i < 10; i++) {
    wheelWith(QPoint(0, -120), Qt::NoModifier, QPointF(widget->width() - 1, 150));
    QVERIFY(widget->xView().min >= -1e-9);
    QVERIFY(widget->xView().max <= 1000.0 + 1e-9);
  }
  QVERIFY(qAbs(widget->xView().min) < 1e-9);
  QVERIFY(qAbs(widget->xView().max - 1000.0) < 1e-9);
  QVERIFY(!widget->isZoomed());
}

void test_CPlotWidget::resetZoom() {
  QVERIFY(!widget->isZoomed());
  wheelWith(QPoint(0, 120), Qt::NoModifier);
  QVERIFY(widget->isZoomed());

  widget->resetZoom();
  QVERIFY(!widget->isZoomed());
  QCOMPARE(widget->xView().min, 0.0);
  QCOMPARE(widget->xView().max, 1000.0);
}

// the focus is drawn over the cached graph, so a focus set after the first paint shows as well
void test_CPlotWidget::focusOverCachedGraph() {
  const QImage before = widget->grab().toImage();
  widget->setFocus(500);
  const QImage after = widget->grab().toImage();
  const qint32 px = qRound(widget->pxOf(500));
  qint32 changed = 0;
  for (qint32 y = 0; y < before.height(); y++) {
    changed += before.pixel(px, y) != after.pixel(px, y) ? 1 : 0;
  }
  QVERIFY(changed > 0);
  widget->setFocus(NOFLOAT);
  QCOMPARE(widget->grab().toImage(), before);
}

// two points at the same x: only the id differs, and the box shows the other value
void test_CPlotWidget::focusOfPointsAtSameX() {
  CPlotData data;
  CPlotData::series_t series;
  series.points = {{0, 0}, {500, 10}, {500, 90}, {1000, 100}};
  series.ids = {0, 1, 2, 3};
  data.addSeries(series);
  widget->setData(data);

  widget->setFocus(500, 1);
  QCOMPARE(widget->getData().focusValue(0), 10.0);
  const QImage first = widget->grab().toImage();
  widget->setFocus(500, 2);
  QCOMPARE(widget->getData().focusValue(0), 90.0);
  QVERIFY(widget->grab().toImage() != first);
}

void test_CPlotWidget::focusKeepsZoom() {
  wheelWith(QPoint(0, 120), Qt::NoModifier);
  const CPlotData::extent_t x0 = widget->xView();

  widget->setFocus(500);
  widget->setSelection(100, 200);
  QCOMPARE(widget->getData().focusX, 500.0);
  QCOMPARE(widget->getData().selectionX1, 100.0);
  QCOMPARE(widget->xView().min, x0.min);
  QCOMPARE(widget->xView().max, x0.max);
}

void test_CPlotWidget::setDataResetsZoom() {
  wheelWith(QPoint(0, 120), Qt::NoModifier);
  QVERIFY(widget->isZoomed());
  widget->setData(lineData());
  QVERIFY(!widget->isZoomed());
}

void test_CPlotWidget::paints() {
  const QImage image = widget->grab().toImage();
  QCOMPARE(image.size(), widget->size() * widget->devicePixelRatioF());
  // the series is drawn: not every pixel has the background colour
  const QRgb background = widget->palette().color(QPalette::Base).rgb();
  bool other = false;
  for (qint32 x = 0; x < image.width() && !other; x++) {
    other = image.pixel(x, image.height() / 2) != background;
  }
  QVERIFY(other);
}

void test_CPlotWidget::pxOfIsInverse() {
  const qreal x = widget->xAt(200);
  QVERIFY(x != NOFLOAT);
  QVERIFY(qAbs(widget->pxOf(x) - 200) < 1e-6);
  QCOMPARE(widget->pxOf(5000), NOFLOAT);
}

void test_CPlotWidget::overlay() {
  const QRect box(10, 10, 20, 20);
  auto isRed = [this]() {
    const QImage image = widget->grab().toImage();
    const qreal dpr = widget->devicePixelRatioF();
    return QColor(image.pixel(qRound(20 * dpr), qRound(20 * dpr))) == QColor(Qt::red);
  };

  widget->setOverlay([box](QPainter& p) { p.fillRect(box, Qt::red); });
  QVERIFY(isRed());
  widget->setOverlay({});
  QVERIFY(!isRed());
}

// the rounded frame is highlighted on request and while the mouse is over the widget
void test_CPlotWidget::highlight() {
  widget->setStyle(CPlotStyle::icon(QFont()));
  // the window may have got an enter event when it was shown
  QEvent leave(QEvent::Leave);
  QApplication::sendEvent(widget, &leave);
  const QImage plain = widget->grab().toImage();

  widget->setHighlight(true);
  const QImage highlighted = widget->grab().toImage();
  QVERIFY(highlighted != plain);
  widget->setHighlight(false);
  QCOMPARE(widget->grab().toImage(), plain);

  QEnterEvent enter(QPointF(200, 150), QPointF(200, 150), widget->mapToGlobal(QPointF(200, 150)));
  QApplication::sendEvent(widget, &enter);
  QCOMPARE(widget->grab().toImage(), highlighted);
  QApplication::sendEvent(widget, &leave);
  QCOMPARE(widget->grab().toImage(), plain);
}

// a range set by the user: shown after a reset and the bound of zoom and pan, as the data's extent without it
void test_CPlotWidget::yRange() {
  widget->setYRange(YSide::eLeft, {-50, 150});
  QCOMPARE(widget->yView(YSide::eLeft).min, -50.0);
  QCOMPARE(widget->yView(YSide::eLeft).max, 150.0);
  QVERIFY(!widget->isZoomed());

  wheelWith(QPoint(0, 120), Qt::ControlModifier);
  QVERIFY(widget->isZoomed());
  drag(QPointF(0, 1000));
  QCOMPARE(widget->yView(YSide::eLeft).max, 150.0);

  widget->resetZoom();
  QCOMPARE(widget->yView(YSide::eLeft).min, -50.0);
  widget->setData(lineData());
  QCOMPARE(widget->yView(YSide::eLeft).min, -50.0);

  widget->setYRange(YSide::eLeft, {});
  QCOMPARE(widget->yView(YSide::eLeft).min, 0.0);
  QCOMPARE(widget->yView(YSide::eLeft).max, 100.0);
}

void test_CPlotWidget::viewChangedByUser() {
  QSignalSpy spy(widget, &CPlotWidget::sigViewChanged);
  widget->setData(lineData());
  widget->setFocus(500);
  widget->resetZoom();
  QCOMPARE(spy.count(), 0);

  wheelWith(QPoint(0, 120), Qt::NoModifier);
  QCOMPARE(spy.count(), 1);
  drag(QPointF(30, 0));
  QVERIFY(spy.count() > 1);
}

void test_CPlotWidget::setXView() {
  QSignalSpy spy(widget, &CPlotWidget::sigViewChanged);
  widget->setXView({200, 400});
  QCOMPARE(widget->xView().min, 200.0);
  QCOMPARE(widget->xView().max, 400.0);
  QVERIFY(widget->isZoomed());
  QCOMPARE(spy.count(), 1);

  // the same view again: no signal
  widget->setXView({200, 400});
  QCOMPARE(spy.count(), 1);
}

void test_CPlotWidget::setXViewKeptInExtent() {
  widget->setXView({900, 1100});
  QCOMPARE(widget->xView().min, 800.0);
  QCOMPARE(widget->xView().max, 1000.0);

  widget->setXView({-100, 100});
  QCOMPARE(widget->xView().min, 0.0);
  QCOMPARE(widget->xView().max, 200.0);
}

void test_CPlotWidget::setXViewWiderThanExtent() {
  widget->setXView({200, 400});
  QSignalSpy spy(widget, &CPlotWidget::sigViewChanged);
  widget->setXView({-500, 2000});
  QCOMPARE(widget->xView().min, 0.0);
  QCOMPARE(widget->xView().max, 1000.0);
  QVERIFY(!widget->isZoomed());
  QCOMPARE(spy.count(), 1);

  // invalid views and an empty graph change nothing
  widget->setXView({});
  widget->setData(CPlotData());
  widget->setXView({200, 400});
  QCOMPARE(spy.count(), 1);
}

QTEST_MAIN(test_CPlotWidget)
#include "test_CPlotWidget.moc"
