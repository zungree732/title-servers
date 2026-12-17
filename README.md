# title-servers

マインクラフト統合版（Windows、[LeviLamina](https://github.com/LiteLDev/LeviLamina) の client 環境）で、外部サーバーにすぐ入れるようにする MOD とリソースパック。

- タイトル画面の「プレイ」の下に **マイサーバー** ボタン（押すとマイサーバーの一覧が開く）
- Realms・マーケットプレイスのボタンを、左下のプロフィール・メールの下に小さく移す
- マイサーバーの画面で、一覧の各サーバーの右に **プレイ** ボタン、一覧の下に **＋サーバーを追加**

確かめた環境：Minecraft 26.60（1.26.60.05）、LeviLamina 26.60.14（LeviLauncher）。ほかの版では動かないことがあります。

## 中身

| 場所 | 中身 |
|---|---|
| `src/` | LeviLamina の MOD（C++）。タイトル画面のボタン `button.title_servers_saved` を受け取り、Ore UI の `/play/servers/saved` を開く |
| `pack/` | リソースパック（タイトル画面の JSON UI `start_screen.json` を書き換える） |
| `tools/oreui_patch.py` | マイサーバー画面（Ore UI）の JS にボタンを足す道具 |

## 作り方（MOD）

[xmake](https://xmake.io) と Visual Studio（C++）が要ります。

```
xmake f -m release -y
xmake
```

`bin/title-servers/` に `manifest.json` と `title-servers.dll` ができます。

## 入れ方

1. **MOD**：`bin/title-servers/` をインスタンスの `mods/` に写す（例 `%LOCALAPPDATA%\LeviLauncher\Instances\<版>\mods\title-servers\`）。ゲームを閉じてから写す。
2. **パック**：`pack/` をリソースパックとして入れ、グローバルリソースで有効にする。
3. **マイサーバー画面**：ゲームを閉じて
   ```
   py -X utf8 tools/oreui_patch.py apply <インスタンスのフォルダ>
   ```
   元のファイルは `index-*.js.orig-title-servers` に残り、`revert` で戻せます。`check` で状態を見られます。ゲームの JS の中の名前を目印にしているので、ゲームの版が違うと `NOT FOUND` と出て何も書き換えません。

外すとき：`mods/title-servers` を消す・グローバルリソースからパックを外す・`oreui_patch.py revert`。

## しくみのメモ

- LeviLamina は自分のメモリ割り当てを使わない MOD を読み込まない（`src/mod/MemoryOperators.cpp`）。
- タイトル画面は MOD の有効化より前に作られるので、フックは load で入れ、画面が開くたびにも登録する。
- Ore UI の Router は `ClientInstance::getCurrentUIRouter` のフックで受け取る（ヘッダーのメンバーの位置は 26.60 の実物とずれていて、読むと落ちた）。

## ライセンス

MIT（`LICENSE`）。Minecraft は Mojang Studios の商標で、このプロジェクトは Mojang・Microsoft とは関係ありません。ゲームのファイルは含みません。
