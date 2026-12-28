// 视觉基线：Apple / Codex 式暖白、浅灰、低饱和蓝绿橙；圆角卡片 + 细边框 + 轻阴影
#pragma once

#include <QColor>

namespace ui {
namespace theme {

inline QColor accent() { return QColor(0x34, 0x78, 0xF6); }   // 清新蓝：路线、选中、主按钮
inline QColor accentDeep() { return QColor(0x2F, 0x6F, 0xE8); }
inline QColor accentSoft() { return QColor(0xEA, 0xF2, 0xFF); }
inline QColor ink() { return QColor(0x24, 0x24, 0x24); }      // 柔和黑正文
inline QColor ink2() { return QColor(0x5F, 0x5F, 0x5D); }     // 次级文字
inline QColor muted() { return QColor(0x8A, 0x8A, 0x88); }    // 辅助文字
inline QColor line() { return QColor(0xE8, 0xE8, 0xE6); }     // 浅暖灰描边
inline QColor canvas() { return QColor(0xF7, 0xF6, 0xF3); }   // 暖白地图底
inline QColor card() { return QColor(0xFF, 0xFF, 0xFF); }
inline QColor sidebar() { return QColor(0xF3, 0xF3, 0xF1); }  // 左侧导航暖灰
inline QColor sage() { return QColor(0x68, 0xA6, 0x8D); }     // 鼠尾草绿
inline QColor orange() { return QColor(0xF2, 0xA6, 0x5A); }   // 柔和橙
inline QColor selected() { return QColor(0xEA, 0xF2, 0xFF); } // 选中浅雾蓝

// POI 类别配色（与 tools/gen_demo_scene.py 中的 cat 编号一致）
inline QColor catColor(int cat) {
    switch (cat) {
        case 1: return QColor(0x4C, 0x8A, 0x6B);
        case 2: return QColor(0x5B, 0x6F, 0xD6);
        case 3: return QColor(0x8C, 0x8C, 0x86);
        case 4: return QColor(0x8E, 0x72, 0xC9);
        case 5: return QColor(0xE0, 0x8A, 0x4F);
        case 6: return QColor(0xC9, 0x60, 0x5E);
        case 7: return QColor(0xB3, 0x87, 0x5B);
        case 8: return QColor(0x4E, 0x9C, 0xBF);
        case 9: return QColor(0x4F, 0x95, 0x8D);
        case 10: return QColor(0x4F, 0xA7, 0xA3);
        case 11: return QColor(0x5C, 0x6B, 0x7A);
        case 12: return QColor(0x8B, 0x84, 0x7D);
        case 13: return QColor(0x7D, 0x87, 0x92);
        case 14: return QColor(0xC4, 0x5B, 0x5B);
        case 15: return QColor(0x8A, 0x62, 0xC2);
        case 16: return QColor(0x4C, 0x97, 0xA8);
        case 17: return QColor(0x4F, 0x88, 0xB0);
        case 18: return QColor(0x4B, 0x7D, 0x97);
        case 19: return QColor(0xA0, 0x81, 0x52);
        case 20: return QColor(0x80, 0x65, 0xB8);
        case 21: return QColor(0xB6, 0x6E, 0x4F);
        case 22: return QColor(0x4F, 0x83, 0x93);
        default: return QColor(0x9A, 0x9A, 0x96);
    }
}

}  // namespace theme
}  // namespace ui
