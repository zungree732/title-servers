# title-servers

マインクラフト統合版（Windows、[LeviLamina](https://github.com/LiteLDev/LeviLamina) の client 環境）で、外部サーバーにすぐ入れるようにする MOD。**MOD だけで動きます**（リソースパックも Python の道具も要りません）。

- タイトル画面の「プレイ」の下に **マイサーバー** ボタン（押すとマイサーバーの一覧が開く）
- Realms・マーケットプレイスのボタンを、左下のプロフィール・メールの下に小さく移す
- マイサーバーの画面で、一覧の各サーバーの右に **プレイ** ボタン、一覧の下に **＋サーバーを追加**
- 切断画面の「戻る」でマイサーバーの一覧へ戻る（下の「切断後の『マイサーバーに戻る』」参照）

確かめた環境：Minecraft 26.60（1.26.60.05）、LeviLamina 26.60.14（LeviLauncher）。ほかの版では動かないことがあります。

## 中身

| 場所 | 中身 |
|---|---|
| `src/mod/TitleServers.cpp`・`TitleServers.h` | LeviLamina の MOD 本体。タイトル画面のボタン `button.title_servers_saved` を受け取って Ore UI の `/play/servers/saved` を開く。起動時（`load`）に Ore UI の JS を書き換え、画面遷移（`/disconnected`）をログに出す |
| `src/mod/StartScreen.cpp`・`StartScreen.h` | タイトル画面の JSON UI（`start.main_buttons_panel`・`start.start_screen_content`）を `UIDefRepository::findDef` のフックで書き換える（リソースパックの代わり） |
| `src/mod/OreUiPatch.cpp`・`OreUiPatch.h` | ゲームの `data\gui\dist\hbui\index-*.js` にマイサーバー画面のボタンと切断画面の変更を当てる（標準ライブラリだけで動く） |
| `src/mod/ReturnRoute.cpp`・`ReturnRoute.h` | タイトル作成後の router 切り替え回数（3回以上で転送とみなす）とタイトル作成の時刻から、抜けた後にゲームが開く「プレイ」画面をマイサーバーの一覧（`/play/servers/saved`）に替えるかの判定（標準ライブラリだけ） |
| `src/mod/BackToSaved.cpp`・`BackToSaved.h` | 切断画面を閉じてタイトル画面に戻ったとき、タイトル画面が実際に動き出してからマイサーバーを開くための待ち（標準ライブラリだけ） |
| `src/mod/MemoryOperators.cpp` | LeviLamina のメモリ割り当てを使うための定義 |

## 作り方（MOD）

[xmake](https://xmake.io) と Visual Studio（C++）が要ります。

```
xmake f -m release -y
xmake
```

`bin/title-servers/` に `manifest.json` と `title-servers.dll` ができます。

## 入れ方

1. ゲームを閉じる。
2. **LeviLauncher で入れる**：[リリース](https://github.com/zungree732/title-servers/releases)の `title-servers-<版>.mcmod` を、LeviLauncher の MOD の画面で取り込む。
   **手で入れる**：リリースの zip の中の `title-servers` フォルダ（自分で作ったときは `bin/title-servers/`）をインスタンスの `mods/` に写す（例 `%LOCALAPPDATA%\LeviLauncher\Instances\<版>\mods\title-servers\`）。
3. ゲームを起動すると、MOD の読み込み時（`load`）に `<exe のあるフォルダ>\data\gui\dist\hbui\index-*.js` が自動で書き換えられる（人手で道具を動かす必要はない）。元のファイルは同じフォルダの `index-*.js.orig-title-servers` に残る。
   - ゲームの JS の中の名前を目印にしているので、対応していない版では `AnchorsMissing` としてログに出し、JS は書き換えない（タイトル画面のボタンなど、ほかの機能は動く）。
   - 書き換えは同じフォルダの一時ファイルに書いてから `rename` で差し替えるので、途中で失敗しても本物の JS を壊さない。

### 0.1.0 から上げる人へ

- **Title Servers のリソースパックは外す**（残っていても壊れないが、パックの方が使われる）。グローバルリソースから Title Servers のパックを外してゲームを起動し直す。
  - なお、パックが残っていてタイトル画面に `title_servers_` がある間は、MOD 側はタイトル画面の JSON UI を書き換えずに元のまま返す。
- 0.1.0 の道具で当てた `index-*.js` の書き換えや控え（`index-*.js.orig-title-servers`）はそのままでよい。MOD が既存の控えを元に新しい差し替えを当て直す。

## 切断後の「マイサーバーに戻る」

- 標準の切断・サーバーからの切断・バージョンの違いの画面では、「戻る」ボタン（中央のボタンは文字が **「マイサーバーに戻る」** になる）で切断画面を閉じると **マイサーバーの一覧（`/play/servers/saved`）** に戻る。
  - マイサーバーから入っていた場合は、ゲームが切断画面の下にマイサーバーを開き直しているので、MOD は切断画面を閉じるだけ（重ねて開くと次の参加が止まる）。
  - フレンド欄など別の画面から入っていた場合は、その画面に戻る。
  - 下に何も無い（タイトル画面だけの）ときは、タイトル画面に戻ってから MOD がマイサーバーを開く。
- 画面右下の B ボタンの操作ガイドは表示の文字（`backToMenu`）は元のままだが、押すと同じくマイサーバーの一覧に戻る。
- Realms からの切断だけは、今まで通り前の画面に戻る。
- **転送で移った先のサーバーから自分で抜けたとき**も、ゲームが開く「プレイ」画面（`/play/all` など）の代わりに **マイサーバーの一覧** に戻る。転送なしで入ったサーバーから抜けたときはゲームの動きのまま（入る前の画面に戻る）。

## 外し方

1. ゲームを閉じる。
2. **`mods/title-servers` を消し、`data\gui\dist\hbui\index-*.js.orig-title-servers` を元の名前に戻す**（インスタンスのフォルダ内で、控えの名前から `.orig-title-servers` を取って `index-*.js` に戻す）。
3. リソースパックが残っていれば、グローバルリソースからも Title Servers のパックを外す。

## しくみのメモ

- LeviLamina は自分のメモリ割り当てを使わない MOD を読み込まない（`src/mod/MemoryOperators.cpp`）。
- タイトル画面は MOD の有効化より前に作られることがあるので、フックは `load` で入れ、ボタンの受け口はタイトル画面のコントローラーの `onCreation` と `onOpen` でも登録を確保する。
- タイトル画面のレイアウト変更は `UIDefRepository::$findDef` のフックで `Json::Value` の写しを書き換えて返す（写しはキャッシュして解放せず、参照が無効にならないようにしている）。
- Ore UI の Router は `ClientInstance::getCurrentUIRouter` のフックで受け取る（ヘッダーのメンバーの位置は 26.60 の実物とずれていて、読むと落ちた）。

## ライセンス

MIT（`LICENSE`）。Minecraft は Mojang Studios の商標で、このプロジェクトは Mojang・Microsoft とは関係ありません。ゲームのファイルは含みません。
