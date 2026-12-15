// 视觉基线：浅色、白卡片、蓝主色（参考高德 / 腾讯地图的克制风格）
#pragma once

#include <QColor>

namespace ui {
namespace theme {

inline QColor accent() { return QColor(0x16, 0x77, 0xFF); }   // 主色：路线、选中、主按钮
inline QColor accentDeep() { return QColor(0x0E, 0x6A, 0xE8); }
inline QColor accentSoft() { return QColor(0xF2, 0xF6, 0xFF); }
inline QColor ink() { return QColor(0x1D, 0x21, 0x29); }      // 正文
inline QColor ink2() { return QColor(0x4E, 0x59, 0x69); }     // 次要文字
inline QColor muted() { return QColor(0x86, 0x90, 0x9C); }    // 辅助文字
inline QColor line() { return QColor(0xE5, 0xE8, 0xEF); }     // 描边
inline QColor canvas() { return QColor(0xF4, 0xF6, 0xF9); }   // 地图底色
inline QColor card() { return QColor(0xFF, 0xFF, 0xFF); }

// POI 类别配色（与 tools/gen_demo_scene.py 中的 cat 编号一致）
inline QColor catColor(int cat) {
    switch (cat) {
        case 1: return QColor(0x16, 0xA3, 0x4A);
        case 2: return QColor(0x4F, 0x46, 0xE5);
        case 3: return QColor(0x64, 0x74, 0x8B);
        case 4: return QColor(0x8B, 0x5C, 0xF6);
        case 5: return QColor(0xF9, 0x73, 0x16);
        case 6: return QColor(0xE1, 0x1D, 0x48);
        case 7: return QColor(0xA1, 0x62, 0x07);
        case 8: return QColor(0x0E, 0xA5, 0xE9);
        case 9: return QColor(0x0F, 0x76, 0x6E);
        case 10: return QColor(0x14, 0xB8, 0xA6);
        case 11: return QColor(0x33, 0x41, 0x55);
        case 12: return QColor(0x78, 0x71, 0x6C);
        case 13: return QColor(0x6B, 0x7A, 0x90);
        case 14: return QColor(0xDC, 0x26, 0x26);
        case 15: return QColor(0x6D, 0x28, 0xD9);
        case 16: return QColor(0x08, 0x91, 0xB2);
        case 17: return QColor(0x02, 0x84, 0xC7);
        case 18: return QColor(0x03, 0x69, 0xA1);
        case 19: return QColor(0xB7, 0x79, 0x1F);
        case 20: return QColor(0x7C, 0x3A, 0xED);
        case 21: return QColor(0xC2, 0x41, 0x0C);
        case 22: return QColor(0x0E, 0x74, 0x90);
        default: return QColor(0x8A, 0x94, 0xA6);
    }
}

}  // namespace theme
}  // namespace ui
