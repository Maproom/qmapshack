/**********************************************************************************************
    Copyright (C) 2020 Oliver Eichler <oliver.eichler@gmx.de>
    Copyright (C) 2021 Henri Hornburg <pingurus@t-online.de>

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

#ifndef CPOIFILEPOI_H
#define CPOIFILEPOI_H

#include <QCoreApplication>
#include <QMutex>
#include <QTimer>

#include "poi/CPoiFilePOIQuery.h"
#include "poi/CPoiIconCategory.h"
#include "poi/CPoiItemPOI.h"
#include "poi/IPoiFile.h"

class QSqlDatabase;
class QSqlError;
class QSqlQuery;

class CPoiFilePOI : public IPoiFile {
  Q_DECLARE_TR_FUNCTIONS(CPoiFilePOI)
 public:
  /** @param fileKey  CPoiFileItem::key, the same on every machine for the same file */
  CPoiFilePOI(const QString& filename, const QString& fileKey, CPoiDraw* parent);
  virtual ~CPoiFilePOI() = default;

  void addTreeWidgetItems(QTreeWidget* widget) override;
  // category, minLon multiplied by 10, minLat multiplied by 10. POIs are loaded in squares of degrees (should be fine
  // enough to not hang the system). maxLonM10 is the last square of the row in view, used for files without R-tree.
  // Returns false if the file cannot be read at all, so further squares would only fail the same way.
  bool loadPOIsFromFile(quint64 categoryID, qint32 minLonM10, qint32 minLatM10, qint32 maxLonM10);

  void draw(IDrawContext::buffer_t& buf) override;

  /// The POIs can be clustered together, so the icon is not necessarily displayed where the POI is.
  ///  Thus the location where to draw the highlight is separately given
  bool findPoiCloseBy(const QPoint& px, QSet<IPoiItem>& poiItems, QList<QPointF>& posPoiHighlight) const override;
  /// The POIs can be clustered together, so the icon is not necessarily displayed where the POI is.
  ///  Thus the location where to draw the highlight is separately given
  void findPoisIn(const QRectF& degRect, QSet<IPoiItem>& pois, QList<QPointF>& posPoiHighlight) override;
  bool getToolTip(const QPoint& px, QString& str) const override;

  static void init() { tagMap = initTagMap(); }

 public slots:
  void slotCheckedStateChanged(QTreeWidgetItem* item) override;

 private:
  struct poiGroup_t {
    /// Area covered by the icon in pixels
    QRectF iconLocation;
    /// Location of the center of the icon in rad
    QPointF iconCenter;
    QSet<quint64> pois;
  };

  enum SqlColumnCategory_e { eSqlColumnCategoryId, eSqlColumnCategoryName, eSqlColumnCategoryParent };

  void getPoiIcon(QPixmap& icon, const poiGroup_t& poiGroup);
  void getPoiIcon(QPixmap& icon, const CPoiItemPOI& poi, const QString& definingTag = "");
  bool overlapsWithIcon(const QRectF& rect) const;
  bool getPoiGroupCloseBy(const QPoint& px, poiGroup_t& poiItem) const;
  /** @brief A range [rad] cut to the file's bounds, in [°]; west past east if they do not meet */
  QRectF withinBounds(const QRectF& rad) const;
  bool loadPoisInSquare(const QSqlDatabase& db, quint64 categoryID, qint32 minLonM10, qint32 minLatM10);
  bool loadPoisInRow(const QSqlDatabase& db, qint32 minLonM10, qint32 maxLonM10, qint32 minLatM10);
  /** @brief Prepare a statement; false if the file cannot be read at all, then the squares stay unloaded and are
   * retried */
  bool prepareQuery(QSqlQuery& query, const QString& sql);
  void logUnreadable(const QSqlError& error);
  /** @brief Report a failed exec() or next(): what was read is kept and the squares count as loaded */
  void logReadError(const QSqlQuery& query);
  bool isLoaded(quint64 categoryID, qint32 minLonM10, qint32 minLatM10) const;
  QList<quint64> poisInSquare(quint64 categoryID, qint32 minLonM10, qint32 minLatM10) const;
  void addPoi(const QSqlQuery& query, quint64 categoryID, qint32 minLonM10, qint32 minLatM10);

  mutable QRecursiveMutex mutex;
  QString filename;
  CPoiFilePOIQuery::Index index = CPoiFilePOIQuery::Index::eUnsupported;
  /** What a POI's `file` is: the base name, told apart from a namesake elsewhere by the file's key. */
  QString fileTag;
  QTimer* loadTimer;
  QString lastUnreadableError;
  QString lastReadError;

  QMap<quint64, Qt::CheckState> categoryActivated;
  QMap<quint64, QString> categoryNames;
  // category, minLon multiplied by 10, minLat multiplied by 10. POIs are loaded in squares of degrees (should be fine
  // enough to not hang the system)
  QMap<quint64, QMap<int, QMap<int, QList<quint64> > > > loadedPoisByArea;
  QMap<quint64, CPoiItemPOI> loadedPois;
  QList<poiGroup_t> displayedPois;
  QRectF bbox;

  static QMap<QString, CPoiIconCategory> tagMap;
  static QMap<QString, CPoiIconCategory> initTagMap();
};

#endif  // CPOIFILEPOI_H
