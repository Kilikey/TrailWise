# -*- coding: utf-8 -*-
"""生成 data/users.csv（12 个账号，供推荐兴趣初始化与 F15 登录使用）。

字段：id,name,salt,hash,interests,role
- interests：分号分隔的兴趣名（或类别名），由 ds::interestMaskFromText 解析成 8 位掩码
- salt：16 位十六进制字符串
- hash：sha256(salt + 初始密码) 的十六进制；CSV 不存明文
- 初始密码见 docs/测试账号.md

修改账号或初始密码后重新运行本脚本即可。
"""
import csv
import hashlib
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, "data", "users.csv")
INIT_PASSWORD = "TrailWise@2026"

# (id, 姓名/登录名, 兴趣, 角色)
USERS = [
    (1, "闭君耀", "历史人文;自然风光;校园学习;摄影打卡", "admin"),
    (2, "石同学", "美食;购物;休闲娱乐", "user"),
    (3, "王同学", "自然风光;休闲娱乐;摄影打卡", "user"),
    (4, "测试账号01", "历史人文", "user"),
    (5, "测试账号02", "自然风光", "user"),
    (6, "测试账号03", "美食", "user"),
    (7, "测试账号04", "购物", "user"),
    (8, "测试账号05", "休闲娱乐", "user"),
    (9, "测试账号06", "运动健身", "user"),
    (10, "测试账号07", "校园学习", "user"),
    (11, "测试账号08", "摄影打卡", "user"),
    (12, "测试账号09", "历史人文;美食;摄影打卡", "user"),
]


def salt_for(uid):
    return hashlib.sha256(("trailwise-salt-%d" % uid).encode("utf-8")).hexdigest()[:16]


def main():
    rows = []
    for uid, name, interests, role in USERS:
        salt = salt_for(uid)
        hash_hex = hashlib.sha256((salt + INIT_PASSWORD).encode("utf-8")).hexdigest()
        rows.append([uid, name, salt, hash_hex, interests, role])
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["id", "name", "salt", "hash", "interests", "role"])
        w.writerows(rows)
    print("写入 %s：%d 个用户（初始密码见 docs/测试账号.md）" % (OUT, len(rows)))


if __name__ == "__main__":
    main()
