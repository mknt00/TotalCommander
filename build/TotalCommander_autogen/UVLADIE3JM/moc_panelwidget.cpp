/****************************************************************************
** Meta object code from reading C++ file 'panelwidget.h'
**
** Created by: The Qt Meta Object Compiler version 68 (Qt 6.4.2)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include <memory>
#include "../../../src/panelwidget.h"
#include <QtGui/qtextcursor.h>
#include <QtCore/qmetatype.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'panelwidget.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 68
#error "This file was generated using the moc from 6.4.2. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

#ifndef Q_CONSTINIT
#define Q_CONSTINIT
#endif

QT_BEGIN_MOC_NAMESPACE
QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
namespace {
struct qt_meta_stringdata_PanelWidget_t {
    uint offsetsAndSizes[48];
    char stringdata0[12];
    char stringdata1[17];
    char stringdata2[1];
    char stringdata3[5];
    char stringdata4[14];
    char stringdata5[19];
    char stringdata6[16];
    char stringdata7[12];
    char stringdata8[6];
    char stringdata9[20];
    char stringdata10[23];
    char stringdata11[6];
    char stringdata12[13];
    char stringdata13[13];
    char stringdata14[15];
    char stringdata15[16];
    char stringdata16[17];
    char stringdata17[11];
    char stringdata18[11];
    char stringdata19[11];
    char stringdata20[11];
    char stringdata21[18];
    char stringdata22[13];
    char stringdata23[16];
};
#define QT_MOC_LITERAL(ofs, len) \
    uint(sizeof(qt_meta_stringdata_PanelWidget_t::offsetsAndSizes) + ofs), len 
Q_CONSTINIT static const qt_meta_stringdata_PanelWidget_t qt_meta_stringdata_PanelWidget = {
    {
        QT_MOC_LITERAL(0, 11),  // "PanelWidget"
        QT_MOC_LITERAL(12, 16),  // "directoryChanged"
        QT_MOC_LITERAL(29, 0),  // ""
        QT_MOC_LITERAL(30, 4),  // "path"
        QT_MOC_LITERAL(35, 13),  // "fileActivated"
        QT_MOC_LITERAL(49, 18),  // "onDirectoryChanged"
        QT_MOC_LITERAL(68, 15),  // "onItemActivated"
        QT_MOC_LITERAL(84, 11),  // "QModelIndex"
        QT_MOC_LITERAL(96, 5),  // "index"
        QT_MOC_LITERAL(102, 19),  // "onItemDoubleClicked"
        QT_MOC_LITERAL(122, 22),  // "onContextMenuRequested"
        QT_MOC_LITERAL(145, 5),  // "point"
        QT_MOC_LITERAL(151, 12),  // "copySelected"
        QT_MOC_LITERAL(164, 12),  // "moveSelected"
        QT_MOC_LITERAL(177, 14),  // "deleteSelected"
        QT_MOC_LITERAL(192, 15),  // "createDirectory"
        QT_MOC_LITERAL(208, 16),  // "refreshDirectory"
        QT_MOC_LITERAL(225, 10),  // "sortByName"
        QT_MOC_LITERAL(236, 10),  // "sortBySize"
        QT_MOC_LITERAL(247, 10),  // "sortByType"
        QT_MOC_LITERAL(258, 10),  // "sortByDate"
        QT_MOC_LITERAL(269, 17),  // "toggleHiddenFiles"
        QT_MOC_LITERAL(287, 12),  // "navigateBack"
        QT_MOC_LITERAL(300, 15)   // "navigateForward"
    },
    "PanelWidget",
    "directoryChanged",
    "",
    "path",
    "fileActivated",
    "onDirectoryChanged",
    "onItemActivated",
    "QModelIndex",
    "index",
    "onItemDoubleClicked",
    "onContextMenuRequested",
    "point",
    "copySelected",
    "moveSelected",
    "deleteSelected",
    "createDirectory",
    "refreshDirectory",
    "sortByName",
    "sortBySize",
    "sortByType",
    "sortByDate",
    "toggleHiddenFiles",
    "navigateBack",
    "navigateForward"
};
#undef QT_MOC_LITERAL
} // unnamed namespace

Q_CONSTINIT static const uint qt_meta_data_PanelWidget[] = {

 // content:
      10,       // revision
       0,       // classname
       0,    0, // classinfo
      18,   14, // methods
       0,    0, // properties
       0,    0, // enums/sets
       0,    0, // constructors
       0,       // flags
       2,       // signalCount

 // signals: name, argc, parameters, tag, flags, initial metatype offsets
       1,    1,  122,    2, 0x06,    1 /* Public */,
       4,    1,  125,    2, 0x06,    3 /* Public */,

 // slots: name, argc, parameters, tag, flags, initial metatype offsets
       5,    1,  128,    2, 0x08,    5 /* Private */,
       6,    1,  131,    2, 0x08,    7 /* Private */,
       9,    1,  134,    2, 0x08,    9 /* Private */,
      10,    1,  137,    2, 0x08,   11 /* Private */,
      12,    0,  140,    2, 0x08,   13 /* Private */,
      13,    0,  141,    2, 0x08,   14 /* Private */,
      14,    0,  142,    2, 0x08,   15 /* Private */,
      15,    0,  143,    2, 0x08,   16 /* Private */,
      16,    0,  144,    2, 0x08,   17 /* Private */,
      17,    0,  145,    2, 0x08,   18 /* Private */,
      18,    0,  146,    2, 0x08,   19 /* Private */,
      19,    0,  147,    2, 0x08,   20 /* Private */,
      20,    0,  148,    2, 0x08,   21 /* Private */,
      21,    0,  149,    2, 0x08,   22 /* Private */,
      22,    0,  150,    2, 0x08,   23 /* Private */,
      23,    0,  151,    2, 0x08,   24 /* Private */,

 // signals: parameters
    QMetaType::Void, QMetaType::QString,    3,
    QMetaType::Void, QMetaType::QString,    3,

 // slots: parameters
    QMetaType::Void, QMetaType::QString,    3,
    QMetaType::Void, 0x80000000 | 7,    8,
    QMetaType::Void, 0x80000000 | 7,    8,
    QMetaType::Void, QMetaType::QPoint,   11,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,

       0        // eod
};

Q_CONSTINIT const QMetaObject PanelWidget::staticMetaObject = { {
    QMetaObject::SuperData::link<QWidget::staticMetaObject>(),
    qt_meta_stringdata_PanelWidget.offsetsAndSizes,
    qt_meta_data_PanelWidget,
    qt_static_metacall,
    nullptr,
    qt_incomplete_metaTypeArray<qt_meta_stringdata_PanelWidget_t,
        // Q_OBJECT / Q_GADGET
        QtPrivate::TypeAndForceComplete<PanelWidget, std::true_type>,
        // method 'directoryChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QString &, std::false_type>,
        // method 'fileActivated'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QString &, std::false_type>,
        // method 'onDirectoryChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QString &, std::false_type>,
        // method 'onItemActivated'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QModelIndex &, std::false_type>,
        // method 'onItemDoubleClicked'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QModelIndex &, std::false_type>,
        // method 'onContextMenuRequested'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QPoint &, std::false_type>,
        // method 'copySelected'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'moveSelected'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'deleteSelected'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'createDirectory'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'refreshDirectory'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'sortByName'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'sortBySize'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'sortByType'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'sortByDate'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'toggleHiddenFiles'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'navigateBack'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'navigateForward'
        QtPrivate::TypeAndForceComplete<void, std::false_type>
    >,
    nullptr
} };

void PanelWidget::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    if (_c == QMetaObject::InvokeMetaMethod) {
        auto *_t = static_cast<PanelWidget *>(_o);
        (void)_t;
        switch (_id) {
        case 0: _t->directoryChanged((*reinterpret_cast< std::add_pointer_t<QString>>(_a[1]))); break;
        case 1: _t->fileActivated((*reinterpret_cast< std::add_pointer_t<QString>>(_a[1]))); break;
        case 2: _t->onDirectoryChanged((*reinterpret_cast< std::add_pointer_t<QString>>(_a[1]))); break;
        case 3: _t->onItemActivated((*reinterpret_cast< std::add_pointer_t<QModelIndex>>(_a[1]))); break;
        case 4: _t->onItemDoubleClicked((*reinterpret_cast< std::add_pointer_t<QModelIndex>>(_a[1]))); break;
        case 5: _t->onContextMenuRequested((*reinterpret_cast< std::add_pointer_t<QPoint>>(_a[1]))); break;
        case 6: _t->copySelected(); break;
        case 7: _t->moveSelected(); break;
        case 8: _t->deleteSelected(); break;
        case 9: _t->createDirectory(); break;
        case 10: _t->refreshDirectory(); break;
        case 11: _t->sortByName(); break;
        case 12: _t->sortBySize(); break;
        case 13: _t->sortByType(); break;
        case 14: _t->sortByDate(); break;
        case 15: _t->toggleHiddenFiles(); break;
        case 16: _t->navigateBack(); break;
        case 17: _t->navigateForward(); break;
        default: ;
        }
    } else if (_c == QMetaObject::IndexOfMethod) {
        int *result = reinterpret_cast<int *>(_a[0]);
        {
            using _t = void (PanelWidget::*)(const QString & );
            if (_t _q_method = &PanelWidget::directoryChanged; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 0;
                return;
            }
        }
        {
            using _t = void (PanelWidget::*)(const QString & );
            if (_t _q_method = &PanelWidget::fileActivated; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 1;
                return;
            }
        }
    }
}

const QMetaObject *PanelWidget::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *PanelWidget::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_meta_stringdata_PanelWidget.stringdata0))
        return static_cast<void*>(this);
    return QWidget::qt_metacast(_clname);
}

int PanelWidget::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QWidget::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 18)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 18;
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 18)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 18;
    }
    return _id;
}

// SIGNAL 0
void PanelWidget::directoryChanged(const QString & _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 0, _a);
}

// SIGNAL 1
void PanelWidget::fileActivated(const QString & _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 1, _a);
}
QT_WARNING_POP
QT_END_MOC_NAMESPACE
