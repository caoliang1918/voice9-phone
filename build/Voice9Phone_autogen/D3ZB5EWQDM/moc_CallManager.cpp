/****************************************************************************
** Meta object code from reading C++ file 'CallManager.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../src/sip/CallManager.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'CallManager.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 69
#error "This file was generated using the moc from 6.11.1. It"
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
struct qt_meta_tag_ZN11CallManagerE_t {};
} // unnamed namespace

template <> constexpr inline auto CallManager::qt_create_metaobjectdata<qt_meta_tag_ZN11CallManagerE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "CallManager",
        "activeCallChanged",
        "",
        "callStateChanged",
        "callDurationChanged",
        "callHistoryChanged",
        "incomingCallReceived",
        "number",
        "name",
        "callEnded",
        "duration",
        "autoAnswerCountdownChanged",
        "makeCall",
        "answerCall",
        "hangupCall",
        "transferCall",
        "target",
        "holdCall",
        "resumeCall",
        "muteAudio",
        "mute",
        "muteVideo",
        "sendDtmf",
        "digits",
        "clearCallHistory",
        "hasActiveCall",
        "isIncoming",
        "isRinging",
        "remoteNumber",
        "remoteName",
        "callDuration",
        "isOnHold",
        "isAudioMuted",
        "isVideoMuted",
        "autoAnswering",
        "autoAnswerCountdown",
        "callStateText"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'activeCallChanged'
        QtMocHelpers::SignalData<void()>(1, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'callStateChanged'
        QtMocHelpers::SignalData<void()>(3, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'callDurationChanged'
        QtMocHelpers::SignalData<void()>(4, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'callHistoryChanged'
        QtMocHelpers::SignalData<void()>(5, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'incomingCallReceived'
        QtMocHelpers::SignalData<void(const QString &, const QString &)>(6, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 7 }, { QMetaType::QString, 8 },
        }}),
        // Signal 'callEnded'
        QtMocHelpers::SignalData<void(const QString &, int)>(9, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 7 }, { QMetaType::Int, 10 },
        }}),
        // Signal 'autoAnswerCountdownChanged'
        QtMocHelpers::SignalData<void()>(11, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'makeCall'
        QtMocHelpers::MethodData<void(const QString &)>(12, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 7 },
        }}),
        // Method 'answerCall'
        QtMocHelpers::MethodData<void()>(13, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'hangupCall'
        QtMocHelpers::MethodData<void()>(14, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'transferCall'
        QtMocHelpers::MethodData<void(const QString &)>(15, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 16 },
        }}),
        // Method 'holdCall'
        QtMocHelpers::MethodData<void()>(17, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'resumeCall'
        QtMocHelpers::MethodData<void()>(18, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'muteAudio'
        QtMocHelpers::MethodData<void(bool)>(19, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::Bool, 20 },
        }}),
        // Method 'muteVideo'
        QtMocHelpers::MethodData<void(bool)>(21, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::Bool, 20 },
        }}),
        // Method 'sendDtmf'
        QtMocHelpers::MethodData<void(const QString &)>(22, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 23 },
        }}),
        // Method 'clearCallHistory'
        QtMocHelpers::MethodData<void()>(24, 2, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties {
        // property 'hasActiveCall'
        QtMocHelpers::PropertyData<bool>(25, QMetaType::Bool, QMC::DefaultPropertyFlags, 0),
        // property 'isIncoming'
        QtMocHelpers::PropertyData<bool>(26, QMetaType::Bool, QMC::DefaultPropertyFlags, 0),
        // property 'isRinging'
        QtMocHelpers::PropertyData<bool>(27, QMetaType::Bool, QMC::DefaultPropertyFlags, 1),
        // property 'remoteNumber'
        QtMocHelpers::PropertyData<QString>(28, QMetaType::QString, QMC::DefaultPropertyFlags, 0),
        // property 'remoteName'
        QtMocHelpers::PropertyData<QString>(29, QMetaType::QString, QMC::DefaultPropertyFlags, 0),
        // property 'callDuration'
        QtMocHelpers::PropertyData<int>(30, QMetaType::Int, QMC::DefaultPropertyFlags, 2),
        // property 'isOnHold'
        QtMocHelpers::PropertyData<bool>(31, QMetaType::Bool, QMC::DefaultPropertyFlags, 1),
        // property 'isAudioMuted'
        QtMocHelpers::PropertyData<bool>(32, QMetaType::Bool, QMC::DefaultPropertyFlags, 1),
        // property 'isVideoMuted'
        QtMocHelpers::PropertyData<bool>(33, QMetaType::Bool, QMC::DefaultPropertyFlags, 1),
        // property 'autoAnswering'
        QtMocHelpers::PropertyData<bool>(34, QMetaType::Bool, QMC::DefaultPropertyFlags, 1),
        // property 'autoAnswerCountdown'
        QtMocHelpers::PropertyData<int>(35, QMetaType::Int, QMC::DefaultPropertyFlags, 6),
        // property 'callStateText'
        QtMocHelpers::PropertyData<QString>(36, QMetaType::QString, QMC::DefaultPropertyFlags, 1),
    };
    QtMocHelpers::UintData qt_enums {
    };
    return QtMocHelpers::metaObjectData<CallManager, qt_meta_tag_ZN11CallManagerE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject CallManager::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN11CallManagerE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN11CallManagerE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN11CallManagerE_t>.metaTypes,
    nullptr
} };

void CallManager::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<CallManager *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->activeCallChanged(); break;
        case 1: _t->callStateChanged(); break;
        case 2: _t->callDurationChanged(); break;
        case 3: _t->callHistoryChanged(); break;
        case 4: _t->incomingCallReceived((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 5: _t->callEnded((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[2]))); break;
        case 6: _t->autoAnswerCountdownChanged(); break;
        case 7: _t->makeCall((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 8: _t->answerCall(); break;
        case 9: _t->hangupCall(); break;
        case 10: _t->transferCall((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 11: _t->holdCall(); break;
        case 12: _t->resumeCall(); break;
        case 13: _t->muteAudio((*reinterpret_cast<std::add_pointer_t<bool>>(_a[1]))); break;
        case 14: _t->muteVideo((*reinterpret_cast<std::add_pointer_t<bool>>(_a[1]))); break;
        case 15: _t->sendDtmf((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 16: _t->clearCallHistory(); break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (CallManager::*)()>(_a, &CallManager::activeCallChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (CallManager::*)()>(_a, &CallManager::callStateChanged, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (CallManager::*)()>(_a, &CallManager::callDurationChanged, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (CallManager::*)()>(_a, &CallManager::callHistoryChanged, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (CallManager::*)(const QString & , const QString & )>(_a, &CallManager::incomingCallReceived, 4))
            return;
        if (QtMocHelpers::indexOfMethod<void (CallManager::*)(const QString & , int )>(_a, &CallManager::callEnded, 5))
            return;
        if (QtMocHelpers::indexOfMethod<void (CallManager::*)()>(_a, &CallManager::autoAnswerCountdownChanged, 6))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: *reinterpret_cast<bool*>(_v) = _t->hasActiveCall(); break;
        case 1: *reinterpret_cast<bool*>(_v) = _t->isIncoming(); break;
        case 2: *reinterpret_cast<bool*>(_v) = _t->isRinging(); break;
        case 3: *reinterpret_cast<QString*>(_v) = _t->remoteNumber(); break;
        case 4: *reinterpret_cast<QString*>(_v) = _t->remoteName(); break;
        case 5: *reinterpret_cast<int*>(_v) = _t->callDuration(); break;
        case 6: *reinterpret_cast<bool*>(_v) = _t->isOnHold(); break;
        case 7: *reinterpret_cast<bool*>(_v) = _t->isAudioMuted(); break;
        case 8: *reinterpret_cast<bool*>(_v) = _t->isVideoMuted(); break;
        case 9: *reinterpret_cast<bool*>(_v) = _t->autoAnswering(); break;
        case 10: *reinterpret_cast<int*>(_v) = _t->autoAnswerCountdown(); break;
        case 11: *reinterpret_cast<QString*>(_v) = _t->callStateText(); break;
        default: break;
        }
    }
}

const QMetaObject *CallManager::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *CallManager::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN11CallManagerE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int CallManager::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 17)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 17;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 17)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 17;
    }
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty
            || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
            || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 12;
    }
    return _id;
}

// SIGNAL 0
void CallManager::activeCallChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void CallManager::callStateChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void CallManager::callDurationChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void CallManager::callHistoryChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}

// SIGNAL 4
void CallManager::incomingCallReceived(const QString & _t1, const QString & _t2)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 4, nullptr, _t1, _t2);
}

// SIGNAL 5
void CallManager::callEnded(const QString & _t1, int _t2)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 5, nullptr, _t1, _t2);
}

// SIGNAL 6
void CallManager::autoAnswerCountdownChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 6, nullptr);
}
QT_WARNING_POP
