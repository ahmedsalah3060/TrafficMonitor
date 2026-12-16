/****************************************************************************
** Meta object code from reading C++ file 'tray_controller.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.2)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../linux/src/ui/tray_controller.h"
#include <QtNetwork/QSslError>
#include <QtGui/qtextcursor.h>
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'tray_controller.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN8tm_linux14TrayControllerE_t {};
} // unnamed namespace

template <> constexpr inline auto tm_linux::TrayController::qt_create_metaobjectdata<qt_meta_tag_ZN8tm_linux14TrayControllerE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "tm_linux::TrayController",
        "ShowOptionsDialog",
        "",
        "initial_tab",
        "ShowSkinDialog",
        "ShowIconSelectDialog",
        "ShowConnectionDetailsDialog",
        "ShowProcessTrafficDialog",
        "ShowHistoryDialog",
        "OpenTaskManager",
        "CheckForUpdates",
        "user_initiated",
        "ShowAboutDialog",
        "OnTick",
        "OnHotkeyTriggered",
        "HotkeyAction",
        "action",
        "ShowContextMenu",
        "QPoint",
        "global_pos"
    };

    QtMocHelpers::UintData qt_methods {
        // Slot 'ShowOptionsDialog'
        QtMocHelpers::SlotData<void(int)>(1, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::Int, 3 },
        }}),
        // Slot 'ShowOptionsDialog'
        QtMocHelpers::SlotData<void()>(1, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::Void),
        // Slot 'ShowSkinDialog'
        QtMocHelpers::SlotData<void()>(4, 2, QMC::AccessPublic, QMetaType::Void),
        // Slot 'ShowIconSelectDialog'
        QtMocHelpers::SlotData<void()>(5, 2, QMC::AccessPublic, QMetaType::Void),
        // Slot 'ShowConnectionDetailsDialog'
        QtMocHelpers::SlotData<void()>(6, 2, QMC::AccessPublic, QMetaType::Void),
        // Slot 'ShowProcessTrafficDialog'
        QtMocHelpers::SlotData<void()>(7, 2, QMC::AccessPublic, QMetaType::Void),
        // Slot 'ShowHistoryDialog'
        QtMocHelpers::SlotData<void(int)>(8, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::Int, 3 },
        }}),
        // Slot 'ShowHistoryDialog'
        QtMocHelpers::SlotData<void()>(8, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::Void),
        // Slot 'OpenTaskManager'
        QtMocHelpers::SlotData<void()>(9, 2, QMC::AccessPublic, QMetaType::Void),
        // Slot 'CheckForUpdates'
        QtMocHelpers::SlotData<void(bool)>(10, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::Bool, 11 },
        }}),
        // Slot 'CheckForUpdates'
        QtMocHelpers::SlotData<void()>(10, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::Void),
        // Slot 'ShowAboutDialog'
        QtMocHelpers::SlotData<void()>(12, 2, QMC::AccessPublic, QMetaType::Void),
        // Slot 'OnTick'
        QtMocHelpers::SlotData<void()>(13, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnHotkeyTriggered'
        QtMocHelpers::SlotData<void(HotkeyAction)>(14, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { 0x80000000 | 15, 16 },
        }}),
        // Slot 'ShowContextMenu'
        QtMocHelpers::SlotData<void(const QPoint &)>(17, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { 0x80000000 | 18, 19 },
        }}),
    };
    QtMocHelpers::UintData qt_properties {
    };
    QtMocHelpers::UintData qt_enums {
    };
    return QtMocHelpers::metaObjectData<TrayController, qt_meta_tag_ZN8tm_linux14TrayControllerE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject tm_linux::TrayController::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN8tm_linux14TrayControllerE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN8tm_linux14TrayControllerE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN8tm_linux14TrayControllerE_t>.metaTypes,
    nullptr
} };

void tm_linux::TrayController::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<TrayController *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->ShowOptionsDialog((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 1: _t->ShowOptionsDialog(); break;
        case 2: _t->ShowSkinDialog(); break;
        case 3: _t->ShowIconSelectDialog(); break;
        case 4: _t->ShowConnectionDetailsDialog(); break;
        case 5: _t->ShowProcessTrafficDialog(); break;
        case 6: _t->ShowHistoryDialog((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 7: _t->ShowHistoryDialog(); break;
        case 8: _t->OpenTaskManager(); break;
        case 9: _t->CheckForUpdates((*reinterpret_cast<std::add_pointer_t<bool>>(_a[1]))); break;
        case 10: _t->CheckForUpdates(); break;
        case 11: _t->ShowAboutDialog(); break;
        case 12: _t->OnTick(); break;
        case 13: _t->OnHotkeyTriggered((*reinterpret_cast<std::add_pointer_t<HotkeyAction>>(_a[1]))); break;
        case 14: _t->ShowContextMenu((*reinterpret_cast<std::add_pointer_t<QPoint>>(_a[1]))); break;
        default: ;
        }
    }
}

const QMetaObject *tm_linux::TrayController::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *tm_linux::TrayController::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN8tm_linux14TrayControllerE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int tm_linux::TrayController::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 15)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 15;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 15)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 15;
    }
    return _id;
}
QT_WARNING_POP
