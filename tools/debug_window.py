"""Windows input for the Wii Party X ImGui helper. Only the UI thread changes the window."""

import ctypes
from ctypes import wintypes
from pathlib import Path
import queue
import threading

import imgui_bundle
from imgui_bundle import hello_imgui

user32 = ctypes.WinDLL("user32", use_last_error=True)
kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

VK_END = 0x23
MOD_NOREPEAT = 0x4000
WM_HOTKEY = 0x0312
WM_QUIT = 0x0012
HOTKEY_ID = 1
SW_SHOWNOACTIVATE = 4
GLFW_FOCUS_ON_SHOW = 0x0002000C
ERROR_ALREADY_EXISTS = 183
SHOW_EVENT = r"Local\WiiPartyX.Debug.Show"

kernel32.CreateEventW.argtypes = [ctypes.c_void_p, wintypes.BOOL, wintypes.BOOL, wintypes.LPCWSTR]
kernel32.CreateEventW.restype = wintypes.HANDLE
kernel32.SetEvent.argtypes = [wintypes.HANDLE]
kernel32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
user32.GetMessageW.argtypes = [ctypes.POINTER(wintypes.MSG), wintypes.HWND, wintypes.UINT, wintypes.UINT]
user32.PostThreadMessageW.argtypes = [wintypes.DWORD, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.IsIconic.argtypes = [wintypes.HWND]
user32.ShowWindow.argtypes = [wintypes.HWND, ctypes.c_int]


def configure_window():
    """Use ImGui's own GLFW window. Showing the menu should leave Dolphin focused."""
    glfw = ctypes.CDLL(str(Path(imgui_bundle.__file__).with_name("glfw3.dll")))
    glfw.glfwSetWindowAttrib.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
    glfw.glfwSetWindowAttrib.restype = None
    glfw.glfwGetWin32Window.argtypes = [ctypes.c_void_p]
    glfw.glfwGetWin32Window.restype = wintypes.HWND
    window = hello_imgui.get_glfw_window_address()
    glfw.glfwSetWindowAttrib(window, GLFW_FOCUS_ON_SHOW, False)
    return glfw.glfwGetWin32Window(window)


def restore_minimized(hwnd):
    if not user32.IsIconic(hwnd):
        return False
    user32.ShowWindow(hwnd, SW_SHOWNOACTIVATE)
    return True


class MenuInstance:
    """An auto-reset event lets a second launch reveal the first window, even while hidden."""

    def __enter__(self):
        ctypes.set_last_error(0)
        self.handle = kernel32.CreateEventW(None, False, False, SHOW_EVENT)
        if not self.handle:
            raise ctypes.WinError(ctypes.get_last_error())
        self.already_running = ctypes.get_last_error() == ERROR_ALREADY_EXISTS
        return self

    def show(self):
        if not kernel32.SetEvent(self.handle):
            raise ctypes.WinError(ctypes.get_last_error())

    def show_requested(self):
        return kernel32.WaitForSingleObject(self.handle, 0) == 0

    def __exit__(self, *exc):
        kernel32.CloseHandle(self.handle)


class EndKey(threading.Thread):
    """Receive even short END taps while Dolphin has focus or ImGui is busy drawing."""

    def __init__(self):
        super().__init__(name="Wii Party X END", daemon=True)
        self.presses = queue.SimpleQueue()
        self.ready = threading.Event()
        self.stopping = threading.Event()
        self.registered = False

    def run(self):
        # GLFW drains the UI thread's Windows message queue. Use our own queue for WM_HOTKEY.
        self.registered = bool(user32.RegisterHotKey(None, HOTKEY_ID, MOD_NOREPEAT, VK_END))
        self.ready.set()
        if not self.registered:
            # Another app may own END. Keep a non-exclusive fallback and let the user know.
            down = bool(user32.GetAsyncKeyState(VK_END) & 0x8000)
            while not self.stopping.wait(0.01):
                state = user32.GetAsyncKeyState(VK_END)
                if not down and state & 0x8001:
                    self.presses.put(True)
                down = bool(state & 0x8000)
            return

        msg = wintypes.MSG()
        try:
            while user32.GetMessageW(ctypes.byref(msg), None, 0, 0) > 0:
                if msg.message == WM_HOTKEY and msg.wParam == HOTKEY_ID:
                    self.presses.put(True)
        finally:
            user32.UnregisterHotKey(None, HOTKEY_ID)

    def toggled(self):
        # Two taps between frames should leave the window in its original state.
        toggle = False
        while True:
            try:
                self.presses.get_nowait()
                toggle = not toggle
            except queue.Empty:
                return toggle

    def __enter__(self):
        self.start()
        self.ready.wait()
        return self

    def __exit__(self, *exc):
        self.stopping.set()
        if self.registered:
            user32.PostThreadMessageW(self.native_id, WM_QUIT, 0, 0)
        self.join(timeout=1)
