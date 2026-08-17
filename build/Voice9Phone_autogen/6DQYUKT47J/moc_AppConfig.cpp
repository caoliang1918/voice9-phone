/****************************************************************************
** Meta object code from reading C++ file 'AppConfig.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../src/config/AppConfig.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'AppConfig.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN9AppConfigE_t {};
} // unnamed namespace

template <> constexpr inline auto AppConfig::qt_create_metaobjectdata<qt_meta_tag_ZN9AppConfigE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "AppConfig",
        "sipServerChanged",
        "",
        "sipPortChanged",
        "sipUsernameChanged",
        "sipPasswordChanged",
        "sipDomainChanged",
        "transportChanged",
        "autoAnswerEnabledChanged",
        "autoAnswerDelayChanged",
        "audioCaptureDeviceChanged",
        "audioPlaybackDeviceChanged",
        "videoCaptureDeviceChanged",
        "enableG729Changed",
        "enableH264Changed",
        "save",
        "load",
        "sipServer",
        "sipPort",
        "sipUsername",
        "sipPassword",
        "sipDomain",
        "transport",
        "autoAnswerEnabled",
        "autoAnswerDelay",
        "audioCaptureDevice",
        "audioPlaybackDevice",
        "videoCaptureDevice",
        "enableG729",
        "enableH264"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'sipServerChanged'
        QtMocHelpers::SignalData<void()>(1, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'sipPortChanged'
        QtMocHelpers::SignalData<void()>(3, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'sipUsernameChanged'
        QtMocHelpers::SignalData<void()>(4, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'sipPasswordChanged'
        QtMocHelpers::SignalData<void()>(5, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'sipDomainChanged'
        QtMocHelpers::SignalData<void()>(6, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'transportChanged'
        QtMocHelpers::SignalData<void()>(7, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'autoAnswerEnabledChanged'
        QtMocHelpers::SignalData<void()>(8, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'autoAnswerDelayChanged'
        QtMocHelpers::SignalData<void()>(9, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'audioCaptureDeviceChanged'
        QtMocHelpers::SignalData<void()>(10, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'audioPlaybackDeviceChanged'
        QtMocHelpers::SignalData<void()>(11, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'videoCaptureDeviceChanged'
        QtMocHelpers::SignalData<void()>(12, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'enableG729Changed'
        QtMocHelpers::SignalData<void()>(13, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'enableH264Changed'
        QtMocHelpers::SignalData<void()>(14, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'save'
        QtMocHelpers::MethodData<void()>(15, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'load'
        QtMocHelpers::MethodData<void()>(16, 2, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties {
        // property 'sipServer'
        QtMocHelpers::PropertyData<QString>(17, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 0),
        // property 'sipPort'
        QtMocHelpers::PropertyData<int>(18, QMetaType::Int, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 1),
        // property 'sipUsername'
        QtMocHelpers::PropertyData<QString>(19, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 2),
        // property 'sipPassword'
        QtMocHelpers::PropertyData<QString>(20, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 3),
        // property 'sipDomain'
        QtMocHelpers::PropertyData<QString>(21, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 4),
        // property 'transport'
        QtMocHelpers::PropertyData<QString>(22, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 5),
        // property 'autoAnswerEnabled'
        QtMocHelpers::PropertyData<bool>(23, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 6),
        // property 'autoAnswerDelay'
        QtMocHelpers::PropertyData<int>(24, QMetaType::Int, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 7),
        // property 'audioCaptureDevice'
        QtMocHelpers::PropertyData<int>(25, QMetaType::Int, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 8),
        // property 'audioPlaybackDevice'
        QtMocHelpers::PropertyData<int>(26, QMetaType::Int, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 9),
        // property 'videoCaptureDevice'
        QtMocHelpers::PropertyData<int>(27, QMetaType::Int, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 10),
        // property 'enableG729'
        QtMocHelpers::PropertyData<bool>(28, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 11),
        // property 'enableH264'
        QtMocHelpers::PropertyData<bool>(29, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 12),
    };
    QtMocHelpers::UintData qt_enums {
    };
    return QtMocHelpers::metaObjectData<AppConfig, qt_meta_tag_ZN9AppConfigE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject AppConfig::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9AppConfigE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9AppConfigE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN9AppConfigE_t>.metaTypes,
    nullptr
} };

void AppConfig::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<AppConfig *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->sipServerChanged(); break;
        case 1: _t->sipPortChanged(); break;
        case 2: _t->sipUsernameChanged(); break;
        case 3: _t->sipPasswordChanged(); break;
        case 4: _t->sipDomainChanged(); break;
        case 5: _t->transportChanged(); break;
        case 6: _t->autoAnswerEnabledChanged(); break;
        case 7: _t->autoAnswerDelayChanged(); break;
        case 8: _t->audioCaptureDeviceChanged(); break;
        case 9: _t->audioPlaybackDeviceChanged(); break;
        case 10: _t->videoCaptureDeviceChanged(); break;
        case 11: _t->enableG729Changed(); break;
        case 12: _t->enableH264Changed(); break;
        case 13: _t->save(); break;
        case 14: _t->load(); break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::sipServerChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::sipPortChanged, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::sipUsernameChanged, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::sipPasswordChanged, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::sipDomainChanged, 4))
            return;
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::transportChanged, 5))
            return;
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::autoAnswerEnabledChanged, 6))
            return;
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::autoAnswerDelayChanged, 7))
            return;
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::audioCaptureDeviceChanged, 8))
            return;
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::audioPlaybackDeviceChanged, 9))
            return;
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::videoCaptureDeviceChanged, 10))
            return;
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::enableG729Changed, 11))
            return;
        if (QtMocHelpers::indexOfMethod<void (AppConfig::*)()>(_a, &AppConfig::enableH264Changed, 12))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: *reinterpret_cast<QString*>(_v) = _t->sipServer(); break;
        case 1: *reinterpret_cast<int*>(_v) = _t->sipPort(); break;
        case 2: *reinterpret_cast<QString*>(_v) = _t->sipUsername(); break;
        case 3: *reinterpret_cast<QString*>(_v) = _t->sipPassword(); break;
        case 4: *reinterpret_cast<QString*>(_v) = _t->sipDomain(); break;
        case 5: *reinterpret_cast<QString*>(_v) = _t->transport(); break;
        case 6: *reinterpret_cast<bool*>(_v) = _t->autoAnswerEnabled(); break;
        case 7: *reinterpret_cast<int*>(_v) = _t->autoAnswerDelay(); break;
        case 8: *reinterpret_cast<int*>(_v) = _t->audioCaptureDevice(); break;
        case 9: *reinterpret_cast<int*>(_v) = _t->audioPlaybackDevice(); break;
        case 10: *reinterpret_cast<int*>(_v) = _t->videoCaptureDevice(); break;
        case 11: *reinterpret_cast<bool*>(_v) = _t->enableG729(); break;
        case 12: *reinterpret_cast<bool*>(_v) = _t->enableH264(); break;
        default: break;
        }
    }
    if (_c == QMetaObject::WriteProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: _t->setSipServer(*reinterpret_cast<QString*>(_v)); break;
        case 1: _t->setSipPort(*reinterpret_cast<int*>(_v)); break;
        case 2: _t->setSipUsername(*reinterpret_cast<QString*>(_v)); break;
        case 3: _t->setSipPassword(*reinterpret_cast<QString*>(_v)); break;
        case 4: _t->setSipDomain(*reinterpret_cast<QString*>(_v)); break;
        case 5: _t->setTransport(*reinterpret_cast<QString*>(_v)); break;
        case 6: _t->setAutoAnswerEnabled(*reinterpret_cast<bool*>(_v)); break;
        case 7: _t->setAutoAnswerDelay(*reinterpret_cast<int*>(_v)); break;
        case 8: _t->setAudioCaptureDevice(*reinterpret_cast<int*>(_v)); break;
        case 9: _t->setAudioPlaybackDevice(*reinterpret_cast<int*>(_v)); break;
        case 10: _t->setVideoCaptureDevice(*reinterpret_cast<int*>(_v)); break;
        case 11: _t->setEnableG729(*reinterpret_cast<bool*>(_v)); break;
        case 12: _t->setEnableH264(*reinterpret_cast<bool*>(_v)); break;
        default: break;
        }
    }
}

const QMetaObject *AppConfig::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *AppConfig::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9AppConfigE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int AppConfig::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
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
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty
            || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
            || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 13;
    }
    return _id;
}

// SIGNAL 0
void AppConfig::sipServerChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void AppConfig::sipPortChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void AppConfig::sipUsernameChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void AppConfig::sipPasswordChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}

// SIGNAL 4
void AppConfig::sipDomainChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 4, nullptr);
}

// SIGNAL 5
void AppConfig::transportChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 5, nullptr);
}

// SIGNAL 6
void AppConfig::autoAnswerEnabledChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 6, nullptr);
}

// SIGNAL 7
void AppConfig::autoAnswerDelayChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 7, nullptr);
}

// SIGNAL 8
void AppConfig::audioCaptureDeviceChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 8, nullptr);
}

// SIGNAL 9
void AppConfig::audioPlaybackDeviceChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 9, nullptr);
}

// SIGNAL 10
void AppConfig::videoCaptureDeviceChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 10, nullptr);
}

// SIGNAL 11
void AppConfig::enableG729Changed()
{
    QMetaObject::activate(this, &staticMetaObject, 11, nullptr);
}

// SIGNAL 12
void AppConfig::enableH264Changed()
{
    QMetaObject::activate(this, &staticMetaObject, 12, nullptr);
}
QT_WARNING_POP
