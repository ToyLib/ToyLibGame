# Orb Hop

丸いキャラクターを操作して、浮かぶ足場を渡る短い3Dアクションです。金色のオーブを3つ集めると、最後の足場にあるゴールのリングが緑色になります。リングの内側に入ればクリアです。足場から落ちるとスタート地点に戻ります。

## 起動

起動アプリ選択ツールで `OrbHop` を選ぶか、ローカルの `ToyGame/Settings/System/Launch_Settings.json` で `"game": "OrbHop"` を指定します。

リポジトリのルートで以下を実行します。

```sh
cmake -B build
cmake --build build --target PrepareRun
(cd build && ./GameApp)
```

| 操作 | キー |
|---|---|
| 移動 | WASD または矢印キー |
| ジャンプ | Space |
| やり直し | R。クリア後は Enter も可 |
