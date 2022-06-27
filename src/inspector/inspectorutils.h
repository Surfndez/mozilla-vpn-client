/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#ifndef INSPECTORUTILS_H
#define INSPECTORUTILS_H

#include <QObject>
#include <QQuickItem>



class InspectorUtils final {
 public:
  // resolves any Query -> QObject
  static QObject* findObject(const QString& query);
  // resolves Query: #$handleNumber -> QObject
  static QObject* findObjectByHandle(const QString& query);
  // resolves Query: #$handleNumber.$propertyName -> QObject
  static QObject* findObjectPropertyByHandle(const QString& query);

  // Serializes the QQuickItem and nested Children
  static QJsonObject serialize(QQuickItem* item);
  // Serializes a QObject, does not query Children.
  static QJsonObject serialize(QObject* item);

  static void annotate(QObject* item);

  // calls a function on a QObject with the given args
  static QVariant call(QObject* item, QString functionName, const QList<QVariant> args);
};

#endif  // INSPECTORUTILS_H
