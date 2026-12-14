/****************************************************************************
** Meta object code from reading C++ file 'dbus_service.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.2)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../linux/src/platform/dbus_service.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'dbus_service.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 69
#error "This file was generated using the moc from 6.11.2. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

#ifndef Q_CONSTINIT
#define Q_CONSTINIT
#endif

QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
QT_WARNING_DISABLE_GCC("-Wuseless-cast")
namespace {
struct qt_meta_tag_ZN8tm_linux20DbusTelemetryServiceE_t {};
} // unnamed namespace

template <> constexpr inline auto tm_linux::DbusTelemetryService::qt_create_metaobjectdata<qt_meta_tag_ZN8tm_linux20DbusTelemetryServiceE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "tm_linux::DbusTelemetryService",
        "D-Bus Interface",
        "org.trafficmonitor.Daemon",
        "MetricsUpdated",
        "",
        "QVariantMap",
        "metrics",
        "PanelClicked",
        "GetMetrics",
        "GetSummary",
        "GetPanelMarkup",
        "GetTooltip",
        "GetGenmonOutput",
        "TriggerPanelClick"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'MetricsUpdated'
        QtMocHelpers::SignalData<void(const QVariantMap &)>(3, 4, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 5, 6 },
        }}),
        // Signal 'PanelClicked'
        QtMocHelpers::SignalData<void()>(7, 4, QMC::AccessPublic, QMetaType::Void),
        // Slot 'GetMetrics'
        QtMocHelpers::SlotData<QVariantMap() const>(8, 4, QMC::AccessPublic, 0x80000000 | 5),
        // Slot 'GetSummary'
        QtMocHelpers::SlotData<QString() const>(9, 4, QMC::AccessPublic, QMetaType::QString),
        // Slot 'GetPanelMarkup'
        QtMocHelpers::SlotData<QString() const>(10, 4, QMC::AccessPublic, QMetaType::QString),
        // Slot 'GetTooltip'
        QtMocHelpers::SlotData<QString() const>(11, 4, QMC::AccessPublic, QMetaType::QString),
        // Slot 'GetGenmonOutput'
        QtMocHelpers::SlotData<QString() const>(12, 4, QMC::AccessPublic, QMetaType::QString),
        // Slot 'TriggerPanelClick'
        QtMocHelpers::SlotData<void()>(13, 4, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties {
    };
    QtMocHelpers::UintData qt_enums {
    };
    QtMocHelpers::UintData qt_constructors {};
    QtMocHelpers::ClassInfos qt_classinfo({
            {    1,    2 },
    });
    return QtMocHelpers::metaObjectData<DbusTelemetryService, qt_meta_tag_ZN8tm_linux20DbusTelemetryServiceE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums, qt_constructors, qt_classinfo);
}
Q_CONSTINIT const QMetaObject tm_linux::DbusTelemetryService::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN8tm_linux20DbusTelemetryServiceE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN8tm_linux20DbusTelemetryServiceE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN8tm_linux20DbusTelemetryServiceE_t>.metaTypes,
    nullptr
} };

void tm_linux::DbusTelemetryService::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<DbusTelemetryService *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->MetricsUpdated((*reinterpret_cast<std::add_pointer_t<QVariantMap>>(_a[1]))); break;
        case 1: _t->PanelClicked(); break;
        case 2: { QVariantMap _r = _t->GetMetrics();
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 3: { QString _r = _t->GetSummary();
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 4: { QString _r = _t->GetPanelMarkup();
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 5: { QString _r = _t->GetTooltip();
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 6: { QString _r = _t->GetGenmonOutput();
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 7: _t->TriggerPanelClick(); break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (DbusTelemetryService::*)(const QVariantMap & )>(_a, &DbusTelemetryService::MetricsUpdated, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (DbusTelemetryService::*)()>(_a, &DbusTelemetryService::PanelClicked, 1))
            return;
    }
}

const QMetaObject *tm_linux::DbusTelemetryService::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *tm_linux::DbusTelemetryService::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN8tm_linux20DbusTelemetryServiceE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int tm_linux::DbusTelemetryService::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 8)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 8;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 8)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 8;
    }
    return _id;
}

// SIGNAL 0
void tm_linux::DbusTelemetryService::MetricsUpdated(const QVariantMap & _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 0, nullptr, _t1);
}

// SIGNAL 1
void tm_linux::DbusTelemetryService::PanelClicked()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}
QT_WARNING_POP
