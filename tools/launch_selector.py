"""Choose the game and rendering backend GameApp starts with."""

import json
from pathlib import Path
from tempfile import NamedTemporaryFile
import tkinter as tk
from tkinter import messagebox, ttk


REPO_ROOT = Path(__file__).resolve().parents[1]
DEFAULT_DIR = REPO_ROOT / "ToyLib/Settings"
LOCAL_DIR = REPO_ROOT / "Game/Settings/System"
LAUNCH_SETTINGS = "Launch_Settings.json"
APPLICATION_SETTINGS = "Application_Settings.json"
BACKENDS = ("VK", "GL")
GAMES = (
    "Fermat",
    "SpiralGalaxy",
    "OniTaiji",
    "RPG",
    "SolarSystem",
    "BlockCascade",
    "VectorWing",
    "OrbHop",
    "LangtonsAnt",
    "DoublePendulum",
)


def read_settings(path):
    try:
        settings = json.loads(path.read_text(encoding="utf-8-sig"))
    except ValueError as error:
        raise ValueError(f"{path.name}: {error}") from error
    if not isinstance(settings, dict):
        raise ValueError(f"{path.name} にはJSONオブジェクトが必要です。")
    return settings


def read_local_settings(name):
    try:
        return read_settings(LOCAL_DIR / name)
    except FileNotFoundError:
        return read_settings(DEFAULT_DIR / name)


def selected_backend(settings):
    if "renderer_backend" not in settings:
        settings = read_settings(DEFAULT_DIR / APPLICATION_SETTINGS)
    # Application treats Vulkan aliases as VK and everything else as GL.
    return "VK" if settings.get("renderer_backend") in ("VK", "Vulkan", "VULKAN") else "GL"


def write_settings(local_path, settings):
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


def save_selection(game, backend):
    if game not in GAMES:
        raise ValueError("起動アプリを選択してください。")
    if backend not in BACKENDS:
        raise ValueError("描画バックエンドを選択してください。")

    launch = read_local_settings(LAUNCH_SETTINGS)
    application = read_local_settings(APPLICATION_SETTINGS)

    for name, settings, key, value in (
        (LAUNCH_SETTINGS, launch, "game", game),
        (APPLICATION_SETTINGS, application, "renderer_backend", backend),
    ):
        path = LOCAL_DIR / name
        if settings.get(key) != value or not path.exists():
            settings[key] = value
            write_settings(path, settings)


class LaunchSelector(ttk.Frame):
    def __init__(self, root):
        super().__init__(root, padding=16)
        self.pack(fill="both", expand=True)
        self.columnconfigure(1, weight=1)

        self.game = tk.StringVar()
        self.backend = tk.StringVar()
        self.status = tk.StringVar()

        ttk.Label(self, text="起動アプリ").grid(row=0, column=0, sticky="w", padx=(0, 10))
        ttk.Combobox(self, textvariable=self.game, values=GAMES, state="readonly").grid(
            row=0, column=1, sticky="ew"
        )
        ttk.Label(self, text="描画バックエンド").grid(
            row=1, column=0, sticky="w", padx=(0, 10), pady=(8, 0)
        )
        ttk.Combobox(self, textvariable=self.backend, values=BACKENDS, state="readonly").grid(
            row=1, column=1, sticky="ew", pady=(8, 0)
        )
        self.save_button = ttk.Button(self, text="保存", command=self.save)
        self.save_button.grid(row=1, column=2, padx=(8, 0), pady=(8, 0))

        ttk.Label(self, text="Game/Settings/System/").grid(
            row=2, column=0, columnspan=3, sticky="w", pady=(12, 0)
        )
        ttk.Label(self, textvariable=self.status, wraplength=460).grid(
            row=3, column=0, columnspan=3, sticky="w", pady=(4, 0)
        )
        self.load()

    def load(self):
        self.game.set("")
        self.backend.set("")
        try:
            launch = read_local_settings(LAUNCH_SETTINGS)
            backend = selected_backend(read_local_settings(APPLICATION_SETTINGS))
        except (OSError, ValueError) as error:
            self.save_button.state(["disabled"])
            self.status.set(f"設定を読み込めません。\n{error}")
            return

        self.save_button.state(["!disabled"])
        self.backend.set(backend)
        game = launch.get("game")
        if game in GAMES:
            self.game.set(game)
            self.status.set("ビルド先には CMake の PrepareRun または CopyRuntimeResources で反映されます。")
        else:
            self.status.set("現在の設定に有効なアプリ名がありません。選択して保存してください。")

    def save(self):
        try:
            save_selection(self.game.get(), self.backend.get())
        except (OSError, ValueError) as error:
            messagebox.showerror("保存できません", str(error), parent=self)
            return
        self.status.set(f"{self.game.get()} / {self.backend.get()} を保存しました。")


def main():
    root = tk.Tk()
    root.title("ToyLibGame 起動アプリ選択")
    LaunchSelector(root)
    root.mainloop()


if __name__ == "__main__":
    main()
