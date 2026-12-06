# qml-overlay-compositor

Niri などの Wayland コンポジタの上に、キー 1 回で開閉できる全画面オーバーレイを出すフレームワークです。
オーバーレイの中は入れ子の Wayland コンポジタになっていて、QML で書いたウィジェット（付箋など）と本物の Wayland アプリ（Thunderbird、Discord、ターミナルなど）を、カードとしてドラッグ移動、リサイズして並べられます。

ライセンスは GPL-3.0-or-later です。

## 構成

| 層 | 中身 | 場所 |
|---|---|---|
| Layer 1 | C++20 / Qt 6 のエンジン。オーバーレイウィンドウ、入れ子コンポジタ、IME 中継、クリップボード同期、IPC | `src/app`, `src/core`, `src/ctl` |
| Layer 2〜3 | QML 部品。`OverlayShell`（自動配置）、`DesktopCard`（カード枠）、`ManagedApp`（起動専用） | `src/app/qml` |
| Layer 4〜5 | ユーザーの `shell.qml` | `~/.config/qml-overlay-compositor/shell.qml` |

`src/core` は Wayland に依存しない純粋なロジック（`layout.json` の読み書き、出力の同定、カードのドラッグ先と回収先の計算、オーバーレイを閉じる判定、IPC プロトコル、リサイズ間引き、text-input-v3 の状態遷移、クリップボードのループ防止、フォーカス巡回の直近使用順）で、単体テストはここを対象にしています。

### Layer 1 の動作

- オーバーレイ: 接続中の画面ごとに `wlr-layer-shell` の overlay 層ウィンドウを 1 枚作ります（LayerShellQt）。各ウィンドウは入れ子コンポジタの `WaylandOutput` です。開閉は全画面一括です。
- 入れ子コンポジタ: `QtWaylandCompositor` に `xdg-shell` と `xdg-decoration`（サーバー側装飾を要求し、クライアント側のタイトルバーを消す）を載せ、ソケット `qml-overlay-0` を公開します。
- 日本語入力: `zwp_text_input_manager_v3` を自前の拡張として実装しています。内側クライアントの `enable` / `set_surrounding_text` / `set_cursor_rectangle` / `commit` などを、外側ウィンドウの `QInputMethod`（Niri 上の fcitx5）への問い合わせ応答に変換し、確定文字列と preedit を内側へ返します。UTF-8 のバイトオフセットと QString の文字位置の変換、preedit 内のカーソル位置もここで扱います。
- クリップボード: 外側の `QClipboard` と内側の選択（retained selection）を双方向に写します。両側がすでに同じ内容を持っている場合は写しません。写す MIME 型は `text/plain;charset=utf-8`、`text/plain`、`text/html`、`text/uri-list`、`image/png` で、テキストには必ず `text/plain;charset=utf-8` を付けます。外側の選択が変わったときにフォーカスのなかった内側のクライアントにも、フォーカスを得た時点でその選択を送ります。
- クリップボードツール: `zwlr_data_control_manager_v1`（wlr-data-control-unstable-v1、バージョン 1）を実装しています。`wl-copy` / `wl-paste` やクリップボードマネージャは、ウィンドウを出さずに内側の選択を読み書きできます。ここで設定した選択は内側の他のクライアントと外側のクリップボードにも写ります。プライマリ選択と、選択を空にする要求には対応していません。
- 外部リンク: 内側で起動するアプリには `OUTER_WAYLAND_DISPLAY` を渡し、`PATH` の先頭に `xdg-open` のラッパーを置きます。ラッパーは `WAYLAND_DISPLAY` を外側に戻してから本物の `xdg-open` を実行するので、リンクは外側のブラウザで開きます。
- IPC: `$XDG_RUNTIME_DIR/qml-overlay-compositor/control.sock` で待ち受けます。
- 画面の切断: 出力が消えると、そこにあったカードは描画されなくなるだけで、アプリは動き続けます。同じモニタが再接続されると元の位置に戻ります。モニタは EDID（メーカー、モデル、シリアル）で同定し、EDID が取れない場合と、同じ型番のモニタが複数ある場合はポート名（`DP-1` など）で区別します。別のモニタが同じポートに挿さっても、そちらへは移りません。

## ビルド

```sh
nix build            # ビルドとテスト（offscreen で実行）
nix flake check
nix develop          # cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
```

成果物は `qml-overlay-compositor`（本体）と `qml-overlay-ctl`（制御 CLI）です。

## 使い方

```sh
qml-overlay-compositor                 # 隠れた状態で起動
qml-overlay-compositor --show          # 表示した状態で起動
qml-overlay-compositor --config ./my-shell.qml
qml-overlay-ctl toggle                 # show | hide | status | reset-layout | reclaim
qml-overlay-ctl focus-next             # 次のカードへフォーカス
qml-overlay-ctl focus-prev             # 前のカードへフォーカス
qml-overlay-ctl apps                   # name を持つ ManagedApp の一覧（JSON）
qml-overlay-ctl toggle-app thunderbird # 止まっていれば起動、動いていれば終了
```

設定ファイルは `--config` の指定、`$XDG_CONFIG_HOME/qml-overlay-compositor/shell.qml`、同梱の `examples/basic/shell.qml` の順に探します。
`qml-overlay-ctl` は表示状態（`visible` または `hidden`）を 1 行で返し、エラー時は終了コード 1 を返します。`apps` と `toggle-app` だけは別の 1 行を返します。
`apps` は `name` を設定した `ManagedApp` を宣言順に、`[{"label":"Thunderbird","name":"thunderbird","running":true}]` の形の 1 行の JSON で返します。`label` を省略した場合は `name` が入ります。`running` はプロセスが動いているかどうかで、ウィンドウの有無は見ません。
`toggle-app <name>` は、その名前のプロセスが止まっていれば起動して `starting` を、動いていれば SIGTERM を送って `stopping` を返します。3 秒で終わらないプロセスは SIGKILL で止めます。この停止はクラッシュとして扱わず、`restartOnCrash` でも再起動しません。該当する名前がなければエラーです。
`focus-next` / `focus-prev` は、全画面のカードを直近に使った順（Alt+Tab と同じ順）に前後へ巡回し、選んだカードを最前面にしてキーボードフォーカスを移します。まだ使っていないカードは、使ったカードの後ろに登録順で並びます。未接続の画面のカードはスキップします。非表示のときはオーバーレイを開き、最も最近／最も昔に使ったカードを選びます。カードがなければ表示するだけです。
巡回中の選択は、`Super` を離したときに確定し、そのカードが最も最近使ったカードになります。確定するまでは、続けて `focus-next` を送るとさらに前に使ったカードへ進みます。外側のコンポジタが `Super` のリリースをオーバーレイへ渡さない場合に備えて、クリック、修飾キー以外のキー入力、オーバーレイを閉じる操作、最後の巡回から 1.5 秒の無操作でも確定します。クリックしたカードや、`defaultFocusAppId` で開いたときに選ばれたカードも、その時点で最も最近使ったカードになります。
Niri では `Mod` 単押しに `qml-overlay-ctl toggle` を割り当てると、オーバーレイを開閉できます。開いている間は、どの画面でもカードのない背景を左クリックするか、フォーカスがカードの外にある状態で `Esc` を押すと、全画面のオーバーレイを閉じます。フォーカスがカード内にあるときは `Esc` を奪いません。
バッファ連携方式は Qt に任せます。Nix パッケージの既定は `wayland-egl` です。入れ子の EGL でこの方式が使えない場合、内側のアプリは共有メモリ (`wl_shm`) で接続できます。共有メモリに対応しないアプリは動作しないことがあります。`QT_WAYLAND_HARDWARE_INTEGRATION` などを明示した場合は Qt がその設定を読みますが、`linux-dmabuf-unstable-v1` の強制指定は、EGL の初期化に失敗した環境でも DMA-BUF を公開し、本体がクラッシュするため避けてください。
`reclaim` は、未接続の出力に置かれて見えなくなっているカードを、プライマリ（なければ先頭）の出力に移し、画面内に収まる位置へ直して `layout.json` に書き込みます。画面より大きいカードは画面の大きさに縮めます。

### Niri の設定例

既存の `binds` に `Mod` の項目を追加してください。

```kdl
spawn-at-startup "qml-overlay-compositor"

binds {
    Mod {
        release { spawn "qml-overlay-ctl" "toggle"; }
    }
    Mod+Tab { spawn "qml-overlay-ctl" "focus-next"; }
    Mod+Shift+Tab { spawn "qml-overlay-ctl" "focus-prev"; }
}
```

`release` を指定すると、ほかのキーを押さずに `Mod` を離したときだけ切り替わります。`Mod` 単押しに対応していないバージョンでは、代わりに `Mod+Grave` などを使ってください。オーバーレイは既定では `Super+Esc`（`Meta+Esc`）を使わないので、Niri 側の `Mod+Escape`（`toggle-keyboard-shortcuts-inhibit`）は変更不要です。

### shell.qml

```qml
import QtQuick
import QmlOverlay

OverlayShell {
    persistLayout: true
    Component.onCompleted: {
        Overlay.defaultFocusAppId = "thunderbird"
        // 必要な場合だけ有効にする（既定は空）。
        // Overlay.emergencyShortcut = "Ctrl+Shift+F12"
    }

    ManagedApp {
        name: "thunderbird"
        label: "Thunderbird"
        command: ["thunderbird"]
        restartOnCrash: true
    }

    DesktopCard {
        cardId: "memo"
        title: "メモ"
        x: 1120; y: 80; width: 320; height: 260
        TextEdit { anchors.fill: parent; anchors.margins: 12 }
    }
}
```

`Overlay.emergencyShortcut` を設定すると、オーバーレイのウィンドウがキー入力を受け取っている間は、カード内にフォーカスがあってもそのキーで閉じられます。Qt の `PortableText` 形式で、同時に押す 1 組だけを指定します。空文字列で無効になります。Niri など外側のコンポジタに奪われない組み合わせを選んでください。

`Overlay.defaultFocusAppId` は既定で空です。設定すると、オーバーレイを開いたとき、その `app_id` を持つ表示可能なウィンドウのうち、最初に登録されたカードにフォーカスします。該当カードがなければフォーカスは指定しません。

`DesktopCard` は任意の QML を中に置けるカード枠です。タイトルバーのドラッグで移動、縁のドラッグでリサイズ、クリックで最前面に来ます。ドラッグ中にポインタが隣の画面に入ると、カードはその画面へ移ります。フォーカス巡回で入力欄に直接フォーカスさせたい場合は、入力欄に `focus: true` を設定できます。
`ManagedApp` は `command` を内側の `WAYLAND_DISPLAY` で起動するだけです。コンポジタが内側のソケットを開く前に起動を求められた場合（`Loader` や `Instantiator` の中の `ManagedApp` など）は、ソケットを開くまで起動を待ちます。`autoStart: false` にすると、起動時には実行せず `toggle-app` を待ちます。`name` は `apps` と `toggle-app` で使う名前で（QML では `id` が予約されているため `name` です）、`label` は一覧に出す表示名です。`OverlayShell` は起動元に関係なく、内側の `xdg-shell` に実際に表示されたトップレベルウィンドウごとに 1 枚のカードを並べます。カードに閉じるボタンはありません。アプリ側でウィンドウを閉じるとカードは消えます。リサイズ中の configure は既定で 50 ms に 1 回に間引きます。

旧設定から移行する場合は、`ManagedApp` から `cardId`、`appId`、`output`、座標・サイズなどカード用のプロパティを取り除いてください。`OverlayShell.unmanagedCard` の指定も不要です。旧 `cardId` の配置を引き継ぎたい場合は、コンポジタを停止してから `layout.json` のキーを実際の `app_id`（例: `foot`）に変更してください。

## layout.json

カードの位置は `$XDG_STATE_HOME/qml-overlay-compositor/layout.json`（既定は `~/.local/state/qml-overlay-compositor/layout.json`）に保存されます。

```json
{
    "version": 1,
    "cards": {
        "foot": {
            "output": { "manufacturer": "Dell Inc.", "model": "U2720Q", "serial": "", "port": "DP-1" },
            "x": 80, "y": 80, "w": 820, "h": 520, "z": 4
        }
    }
}
```

- ウィンドウのキーは、最初に表示された時点の `app_id` です。空の場合に限りタイトルを使い、両方空なら `window` を使います。使用中のキーと重複する場合は `foot#2`、`foot#3` のように最小の空き番号を使います。すでに表示中のカードは、別のカードが閉じても番号を変えません。同じアプリの複数ウィンドウを開き直すと、その表示順に空いている配置を割り当てます。
- QML ウィジェットは設定の `cardId` がキーです。`cardId` を省略したウィジェットは保存しません。
- `x`, `y` はその出力の左上からの位置、`w`, `h` はカード全体（タイトルバー込み）の大きさ、`z` は重なり順です。
- `output` は文字列（ポート名）でも書けます。
- 保存がなければ、ウィンドウはプライマリ画面に少しずつずらして並び、QML ウィジェットは `shell.qml` の値で配置します。`reset-layout` は保存を消してカードを初期配置に戻します。
- `persistLayout: false` にすると、保存済みの配置を適用せず、変更も保存しません。
- 書き込みは一時ファイルへの書き出しとリネームで行うので、途中で落ちても壊れたファイルは残りません。読めないファイルは `layout.json.corrupt-<日時>` に退避してから空の状態で始めます。

## 既知の制約

- 外側の Wayland コンポジタがキーボードフォーカスの移動を決めます。Niri では `NIRI_SOCKET` が引き継がれていれば出力の切り替えも要求します。他のコンポジタで別画面へフォーカスできるかは、その実装に依存します。
- 日本語入力の中継は単体テストで状態遷移と変換を確かめていますが、実機の fcitx5 との組み合わせはまだ確認していません。text-input-v3 を使わないクライアント（X11 アプリ、古い Electron）では IME は中継されません。
- Wayland では外側のクリップボードの変更はフォーカスのあるクライアントにしか通知されません。オーバーレイを閉じている間に外でコピーした内容は、オーバーレイを開いてフォーカスを得た時点で内側に写る想定ですが、実機では未確認です。
- クライアントからの移動要求（独自タイトルバーのドラッグ）はカードごと動かしますが、元の画面の外へは出ません。クライアントからのリサイズ要求には従いません。
- 単一インスタンスのアプリ（Thunderbird、Discord など）は、外側ですでに起動していると内側では開かず、外側のインスタンスに処理を渡します。
- `ManagedApp` は X11 へ逃げないよう `GDK_BACKEND=wayland` などを設定し、`DISPLAY` と `XAUTHORITY` を外します。X11 専用アプリは起動できません。
- Nix でビルドした本体は Qt の環境変数（`QT_PLUGIN_PATH` など）を設定したラッパーから起動されるため、内側で起動する Qt アプリにもその値が引き継がれます。
