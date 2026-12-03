"""Choose which application GameApp starts by editing its local launch settings."""

import json
from pathlib import Path
from tempfile import NamedTemporaryFile
import tkinter as tk
from tkinter import messagebox, ttk


REPO_ROOT = Path(__file__).resolve().parents[1]
DEFAULT_SETTINGS = REPO_ROOT / "ToyLib/Settings/Launch_Settings.json"
LOCAL_SETTINGS = REPO_ROOT / "ToyGame/Settings/System/Launch_Settings.json"
GAMES = (
    "Fermat",
    "SpiralGalaxy",
    "OniTaiji",
    "RPG",
    "SolarSystem",
    "BlockCascade",
    "VectorWing",
    "OrbHop",
)


def read_settings(local_path):
    try:
        text = local_path.read_text(encoding="utf-8-sig")
    except FileNotFoundError:
        text = DEFAULT_SETTINGS.read_text(encoding="utf-8-sig")
    settings = json.loads(text)
    if not isinstance(settings, dict):
        raise ValueError("起動設定にはJSONオブジェクトが必要です。")
    return settings


def save_game(local_path, game):
    if game not in GAMES:
        raise ValueError("起動アプリを選択してください。")
    settings = read_settings(local_path)
    settings["game"] = game
    local_path.parent.mkdir(parents=True, exist_ok=True)

    # GameApp が書き込み途中のJSONを読まないよう、同じフォルダで置き換える。
    temporary_path = None
    try:
        with NamedTemporaryFile(
            mode="w", encoding="utf-8", dir=local_path.parent, delete=False
        ) as temporary:
            temporary_path = Path(temporary.name)
            json.dump(settings, temporary, ensure_ascii=False, indent=2)
            temporary.write("\n")
        temporary_path.replace(local_path)
    finally:
        if temporary_path is not None:
            temporary_path.unlink(missing_ok=True)


class LaunchSelector(ttk.Frame):
    def __init__(self, root):
        super().__init__(root, padding=16)
        self.pack(fill="both", expand=True)
        self.columnconfigure(1, weight=1)

        self.game = tk.StringVar()
        self.status = tk.StringVar()

        ttk.Label(self, text="起動アプリ").grid(row=0, column=0, sticky="w", padx=(0, 10))
        ttk.Combobox(self, textvariable=self.game, values=GAMES, state="readonly").grid(
            row=0, column=1, sticky="ew"
        )
        self.save_button = ttk.Button(self, text="保存", command=self.save)
        self.save_button.grid(row=0, column=2, padx=(8, 0))

        ttk.Label(self, text="ToyGame/Settings/System/Launch_Settings.json").grid(
            row=1, column=0, columnspan=3, sticky="w", pady=(12, 0)
        )
        ttk.Label(self, textvariable=self.status, wraplength=460).grid(
            row=2, column=0, columnspan=3, sticky="w", pady=(4, 0)
        )
        self.load()

    def load(self):
        self.game.set("")
        try:
            settings = read_settings(LOCAL_SETTINGS)
        except (OSError, ValueError) as error:
            self.save_button.state(["disabled"])
            self.status.set(f"起動設定を読み込めません。\n{error}")
            return

        self.save_button.state(["!disabled"])
        game = settings.get("game")
        if game in GAMES:
            self.game.set(game)
            self.status.set("ビルド先には CMake の PrepareRun または CopyRuntimeResources で反映されます。")
        else:
            self.status.set("現在の設定に有効なアプリ名がありません。選択して保存してください。")

    def save(self):
        try:
            save_game(LOCAL_SETTINGS, self.game.get())
        except (OSError, ValueError) as error:
            messagebox.showerror("保存できません", str(error), parent=self)
            return
        self.status.set(f"{self.game.get()} を保存しました。")


def main():
    root = tk.Tk()
    root.title("ToyLibGame 起動アプリ選択")
    LaunchSelector(root)
    root.mainloop()


if __name__ == "__main__":
    main()
