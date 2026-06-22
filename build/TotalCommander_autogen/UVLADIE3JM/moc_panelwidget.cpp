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
struct qt_meta_stringdata_DragDropTreeView_t {
    uint offsetsAndSizes[14];
    char stringdata0[17];
    char stringdata1[13];
    char stringdata2[1];
    char stringdata3[6];
    char stringdata4[10];
    char stringdata5[15];
    char stringdata6[7];
};
#define QT_MOC_LITERAL(ofs, len) \
    uint(sizeof(qt_meta_stringdata_DragDropTreeView_t::offsetsAndSizes) + ofs), len 
Q_CONSTINIT static const qt_meta_stringdata_DragDropTreeView_t qt_meta_stringdata_DragDropTreeView = {
    {
        QT_MOC_LITERAL(0, 16),  // "DragDropTreeView"
        QT_MOC_LITERAL(17, 12),  // "filesDropped"
        QT_MOC_LITERAL(30, 0),  // ""
        QT_MOC_LITERAL(31, 5),  // "paths"
        QT_MOC_LITERAL(37, 9),  // "targetDir"
        QT_MOC_LITERAL(47, 14),  // "Qt::DropAction"
        QT_MOC_LITERAL(62, 6)   // "action"
    },
    "DragDropTreeView",
    "filesDropped",
    "",
    "paths",
    "targetDir",
    "Qt::DropAction",
    "action"
};
#undef QT_MOC_LITERAL
} // unnamed namespace

Q_CONSTINIT static const uint qt_meta_data_DragDropTreeView[] = {

 // content:
      10,       // revision
       0,       // classname
       0,    0, // classinfo
       1,   14, // methods
       0,    0, // properties
       0,    0, // enums/sets
       0,    0, // constructors
       0,       // flags
       1,       // signalCount

 // signals: name, argc, parameters, tag, flags, initial metatype offsets
       1,    3,   20,    2, 0x06,    1 /* Public */,

 // signals: parameters
    QMetaType::Void, QMetaType::QStringList, QMetaType::QString, 0x80000000 | 5,    3,    4,    6,

       0        // eod
};

Q_CONSTINIT const QMetaObject DragDropTreeView::staticMetaObject = { {
    QMetaObject::SuperData::link<QTreeView::staticMetaObject>(),
    qt_meta_stringdata_DragDropTreeView.offsetsAndSizes,
    qt_meta_data_DragDropTreeView,
    qt_static_metacall,
    nullptr,
    qt_incomplete_metaTypeArray<qt_meta_stringdata_DragDropTreeView_t,
        // Q_OBJECT / Q_GADGET
        QtPrivate::TypeAndForceComplete<DragDropTreeView, std::true_type>,
        // method 'filesDropped'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QStringList &, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QString &, std::false_type>,
        QtPrivate::TypeAndForceComplete<Qt::DropAction, std::false_type>
    >,
    nullptr
} };

void DragDropTreeView::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    if (_c == QMetaObject::InvokeMetaMethod) {
        auto *_t = static_cast<DragDropTreeView *>(_o);
        (void)_t;
        switch (_id) {
        case 0: _t->filesDropped((*reinterpret_cast< std::add_pointer_t<QStringList>>(_a[1])),(*reinterpret_cast< std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast< std::add_pointer_t<Qt::DropAction>>(_a[3]))); break;
        default: ;
        }
    } else if (_c == QMetaObject::IndexOfMethod) {
        int *result = reinterpret_cast<int *>(_a[0]);
        {
            using _t = void (DragDropTreeView::*)(const QStringList & , const QString & , Qt::DropAction );
            if (_t _q_method = &DragDropTreeView::filesDropped; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 0;
                return;
            }
        }
    }
}

const QMetaObject *DragDropTreeView::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *DragDropTreeView::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_meta_stringdata_DragDropTreeView.stringdata0))
        return static_cast<void*>(this);
    return QTreeView::qt_metacast(_clname);
}

int DragDropTreeView::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QTreeView::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 1)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 1;
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 1)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 1;
    }
    return _id;
}

// SIGNAL 0
void DragDropTreeView::filesDropped(const QStringList & _t1, const QString & _t2, Qt::DropAction _t3)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))), const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t2))), const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t3))) };
    QMetaObject::activate(this, &staticMetaObject, 0, _a);
}
namespace {
struct qt_meta_stringdata_PanelWidget_t {
    uint offsetsAndSizes[70];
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
    char stringdata15[15];
    char stringdata16[16];
    char stringdata17[17];
    char stringdata18[11];
    char stringdata19[11];
    char stringdata20[11];
    char stringdata21[11];
    char stringdata22[18];
    char stringdata23[13];
    char stringdata24[16];
    char stringdata25[13];
    char stringdata26[17];
    char stringdata27[13];
    char stringdata28[12];
    char stringdata29[14];
    char stringdata30[15];
    char stringdata31[6];
    char stringdata32[10];
    char stringdata33[15];
    char stringdata34[7];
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
        QT_MOC_LITERAL(177, 14),  // "pasteClipboard"
        QT_MOC_LITERAL(192, 14),  // "deleteSelected"
        QT_MOC_LITERAL(207, 15),  // "createDirectory"
        QT_MOC_LITERAL(223, 16),  // "refreshDirectory"
        QT_MOC_LITERAL(240, 10),  // "sortByName"
        QT_MOC_LITERAL(251, 10),  // "sortBySize"
        QT_MOC_LITERAL(262, 10),  // "sortByType"
        QT_MOC_LITERAL(273, 10),  // "sortByDate"
        QT_MOC_LITERAL(284, 17),  // "toggleHiddenFiles"
        QT_MOC_LITERAL(302, 12),  // "navigateBack"
        QT_MOC_LITERAL(315, 15),  // "navigateForward"
        QT_MOC_LITERAL(331, 12),  // "openSelected"
        QT_MOC_LITERAL(344, 16),  // "openSelectedWith"
        QT_MOC_LITERAL(361, 12),  // "openInEditor"
        QT_MOC_LITERAL(374, 11),  // "zipSelected"
        QT_MOC_LITERAL(386, 13),  // "unzipSelected"
        QT_MOC_LITERAL(400, 14),  // "onFilesDropped"
        QT_MOC_LITERAL(415, 5),  // "paths"
        QT_MOC_LITERAL(421, 9),  // "targetDir"
        QT_MOC_LITERAL(431, 14),  // "Qt::DropAction"
        QT_MOC_LITERAL(446, 6)   // "action"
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
    "pasteClipboard",
    "deleteSelected",
    "createDirectory",
    "refreshDirectory",
    "sortByName",
    "sortBySize",
    "sortByType",
    "sortByDate",
    "toggleHiddenFiles",
    "navigateBack",
    "navigateForward",
    "openSelected",
    "openSelectedWith",
    "openInEditor",
    "zipSelected",
    "unzipSelected",
    "onFilesDropped",
    "paths",
    "targetDir",
    "Qt::DropAction",
    "action"
};
#undef QT_MOC_LITERAL
} // unnamed namespace

Q_CONSTINIT static const uint qt_meta_data_PanelWidget[] = {

 // content:
      10,       // revision
       0,       // classname
       0,    0, // classinfo
      25,   14, // methods
       0,    0, // properties
       0,    0, // enums/sets
       0,    0, // constructors
       0,       // flags
       2,       // signalCount

 // signals: name, argc, parameters, tag, flags, initial metatype offsets
       1,    1,  164,    2, 0x06,    1 /* Public */,
       4,    1,  167,    2, 0x06,    3 /* Public */,

 // slots: name, argc, parameters, tag, flags, initial metatype offsets
       5,    1,  170,    2, 0x08,    5 /* Private */,
       6,    1,  173,    2, 0x08,    7 /* Private */,
       9,    1,  176,    2, 0x08,    9 /* Private */,
      10,    1,  179,    2, 0x08,   11 /* Private */,
      12,    0,  182,    2, 0x08,   13 /* Private */,
      13,    0,  183,    2, 0x08,   14 /* Private */,
      14,    0,  184,    2, 0x08,   15 /* Private */,
      15,    0,  185,    2, 0x08,   16 /* Private */,
      16,    0,  186,    2, 0x08,   17 /* Private */,
      17,    0,  187,    2, 0x08,   18 /* Private */,
      18,    0,  188,    2, 0x08,   19 /* Private */,
      19,    0,  189,    2, 0x08,   20 /* Private */,
      20,    0,  190,    2, 0x08,   21 /* Private */,
      21,    0,  191,    2, 0x08,   22 /* Private */,
      22,    0,  192,    2, 0x08,   23 /* Private */,
      23,    0,  193,    2, 0x08,   24 /* Private */,
      24,    0,  194,    2, 0x08,   25 /* Private */,
      25,    0,  195,    2, 0x08,   26 /* Private */,
      26,    0,  196,    2, 0x08,   27 /* Private */,
      27,    0,  197,    2, 0x08,   28 /* Private */,
      28,    0,  198,    2, 0x08,   29 /* Private */,
      29,    0,  199,    2, 0x08,   30 /* Private */,
      30,    3,  200,    2, 0x08,   31 /* Private */,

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
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void, QMetaType::QStringList, QMetaType::QString, 0x80000000 | 33,   31,   32,   34,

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
        // method 'pasteClipboard'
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
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'openSelected'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'openSelectedWith'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'openInEditor'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'zipSelected'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'unzipSelected'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'onFilesDropped'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QStringList &, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QString &, std::false_type>,
        QtPrivate::TypeAndForceComplete<Qt::DropAction, std::false_type>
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
        case 8: _t->pasteClipboard(); break;
        case 9: _t->deleteSelected(); break;
        case 10: _t->createDirectory(); break;
        case 11: _t->refreshDirectory(); break;
        case 12: _t->sortByName(); break;
        case 13: _t->sortBySize(); break;
        case 14: _t->sortByType(); break;
        case 15: _t->sortByDate(); break;
        case 16: _t->toggleHiddenFiles(); break;
        case 17: _t->navigateBack(); break;
        case 18: _t->navigateForward(); break;
        case 19: _t->openSelected(); break;
        case 20: _t->openSelectedWith(); break;
        case 21: _t->openInEditor(); break;
        case 22: _t->zipSelected(); break;
        case 23: _t->unzipSelected(); break;
        case 24: _t->onFilesDropped((*reinterpret_cast< std::add_pointer_t<QStringList>>(_a[1])),(*reinterpret_cast< std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast< std::add_pointer_t<Qt::DropAction>>(_a[3]))); break;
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
        if (_id < 25)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 25;
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 25)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 25;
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
