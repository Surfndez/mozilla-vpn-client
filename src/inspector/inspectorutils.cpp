/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "inspectorutils.h"
#include "qmlengineholder.h"
#include "logger.h"


#include <QBuffer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QMetaObject>
#include <QNetworkAccessManager>
#include <QPixmap>
#include <QQuickItem>
#include <QQuickWindow>
#include <QPointer>




namespace{
  Logger logger(LOG_INSPECTOR, "InspectorUtils");


  constexpr auto HANDLE_PROP = "__inspectorhandle__";
  // Counts up for all objects we serialzed, so we can find them later;
  uint64_t s_handles = 0;
  QMap<uint64_t, QPointer<QObject>>  s_handleMap; 
}



// static
QObject* InspectorUtils::findObject(const QString& query) {
  if(query.startsWith("#")){
    return findObjectByHandle(query);
  }

  QStringList parts = query.split("/");
  Q_ASSERT(!parts.isEmpty());

  QQuickItem* parent = nullptr;
  QQmlApplicationEngine* engine = QmlEngineHolder::instance()->engine();
  for (QObject* rootObject : engine->rootObjects()) {
    if (!rootObject) {
      continue;
    }

    parent = rootObject->findChild<QQuickItem*>(parts[0]);
    if (parent) {
      break;
    }
  }

  if (!parent) {
    if (parts.length() == 1) {
      int id = qmlTypeId("Mozilla.VPN", 1, 0, qPrintable(parts[0]));
      return engine->singletonInstance<QObject*>(id);
    }
    return parent;
  }

  for (int i = 1; i < parts.length(); ++i) {
    QList<QQuickItem*> children = parent->childItems();

    bool found = false;
    for (QQuickItem* item : children) {
      if (item->objectName() == parts[i]) {
        parent = item;
        found = true;
        break;
      }
    }

    if (!found) {
      QQuickItem* contentItem =
          parent->property("contentItem").value<QQuickItem*>();
      if (!contentItem) {
        return nullptr;
      }

      QList<QQuickItem*> contentItemChildren = contentItem->childItems();

      for (QQuickItem* item : contentItemChildren) {
        if (item->objectName() == parts[i]) {
          parent = item;
          found = true;
          break;
        }
      }
    }

    if (!found) {
      return nullptr;
    }
  }

  return parent;
}
// static
// this resolves the Query -> "#12345" to a valid QObject or a nullptr, in case it's invalid
QObject* InspectorUtils::findObjectByHandle(const QString& query) {
  Q_ASSERT(query.startsWith("#")); // Why would we call that otherwise?
  if(query.contains(".")){
    return findObjectPropertyByHandle(query);
  }
  bool ok= false;
  uint64_t handle = query.mid(1).toUInt(&ok);
  if(!ok){
    return nullptr;
  }
  if(!s_handleMap.contains(handle)){
    return nullptr;
  }
  QPointer<QObject> handle_pointer = s_handleMap[handle];
  if(handle_pointer.isNull()){
    return nullptr;
  }
  return handle_pointer.get();
}

// static
// this resolves the Query -> "#12345.propertyName" to a valid QObject or a nullptr, in case it's invalid
QObject* InspectorUtils::findObjectPropertyByHandle(const QString& query) {
  Q_ASSERT(query.startsWith("#")); // Why would we call that otherwise?
  Q_ASSERT(query.contains("."));

  auto parts = query.split(".");
  auto parent = findObjectByHandle(parts.first());
  if(parent == nullptr){
    logger.error() << "findObjectPropertyByHandle -> No Parent for " << query;
    return nullptr;
  }
  auto prop_name = parts.last();
  auto prop = parent->property(prop_name.toLocal8Bit().data());
  if(!prop.isValid()){
    logger.error() << "findObjectPropertyByHandle -> No Prop for " << parts.last();
    return nullptr;
  }
  if(prop.isNull()){
    logger.error() << "findObjectPropertyByHandle -> Prop is nullptr " << parts.last();
    return nullptr;
  }
  auto out = (QObject*) prop.constData();
  if(out == nullptr){
    logger.error() << "findObjectPropertyByHandle -> Prop is nullptr " << parts.last();
  }
  return out; // Todo: Find out why this wont work >:c
}

// static
QJsonObject InspectorUtils::serialize(QQuickItem* item) {
  auto out = serialize((QObject*) item);
  QJsonArray subView;
  auto children = item->childItems();
  for (auto& c : children) {
    subView.append(serialize(c));
  }
  out["subItems"] = subView;
  return out;
}

// static
QJsonObject InspectorUtils::serialize(QObject* item) {
  QJsonObject out;
  if (item == nullptr) {
    return out;
  }
  auto metaObject = item->metaObject();
  InspectorUtils::annotate(item);
  
  out["__class__"] = metaObject->className();
  out[HANDLE_PROP] = item->property(HANDLE_PROP).toString();

  // Serialize the Properties
  int propertyCount = metaObject->propertyCount();
  out["__propertyCount__"] = propertyCount;
  QJsonArray props;
  for (int i = 0; i < metaObject->propertyCount(); i++) {
    auto property = metaObject->property(i);
    if (!property.isValid()) {
      continue;
    }
    QJsonObject prop;
    auto name = property.name();
    auto value = property.read(item);
    if(property.hasNotifySignal()){
      out["signal"] = QString::fromLocal8Bit(property.notifySignal().name());
    }
    out["writeable"] = property.isWritable();
    if (value.canConvert<QJsonValue>()) {
      out[name] = value.toJsonValue();
    } else if (value.canConvert<QString>()) {
      out[name] = value.toString();
    } else if (value.canConvert<QStringList>()) {
      auto list = value.toStringList();
      QJsonArray somelist;
      for (const QString& s : list) {
        somelist.append(s);
      }
      out[name] = somelist;
    } else {
      out[name] = value.typeName();
    }
  }
  // Methods: 
  QJsonArray methods;
  for (int i = 0; i < metaObject->methodCount(); i++) {
    QMetaMethod meta_method = metaObject->method(i);
    if(meta_method.access() != QMetaMethod::Access::Public){
      // Don't expose private stuff for now.
      continue; 
    } 
    if(meta_method.methodType() == QMetaMethod::MethodType::Constructor){
      // Also don't expose the constructor. 
      continue;
    }
    QJsonObject method;
    method["name"] = QString::fromLocal8Bit(meta_method.name());
    method["returns"] = meta_method.returnMetaType().name();
    QJsonArray args;
    for (int x = 0; x < meta_method.parameterCount(); x++) {
      args.append(meta_method.parameterMetaType(x).name());
    }
    method["args"]=args;
    
    switch (meta_method.methodType())
    {
    case QMetaMethod::MethodType::Signal:
       method["type"]="Signal";
      break;
    case QMetaMethod::MethodType::Method:
       method["type"]="Method";
      break;
    case QMetaMethod::MethodType::Slot:
       method["type"]="Slot";
      break;
    }

    methods.append(method);
  }
  out["methods"]=methods;
  return out;
}

// static
// This function checks if the inspector touched this object already.
// If not, we add a handle and save a weak_ref to it.
void InspectorUtils::annotate(QObject* item) {
  QVariant maybehandle = item->property(HANDLE_PROP);
  if(maybehandle.isValid()){
    // We aleady created a handle, so all good :)
    return;
  }
  item->setProperty(HANDLE_PROP,QString::number(s_handles));
  // Create a QPointer and store that.
  // QPointer will register to the deletion of the obj and set itself to null
  // so we don't query dead memory :) 
  s_handleMap.insert(s_handles,QPointer<QObject>(item));
  s_handles++;
}

//QVariant InspectorUtils::call(QObject* item, QString functionName, const QList<QVariant> args){
//  
//}