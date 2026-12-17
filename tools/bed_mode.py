"""Local host helper for Steam Link. No network listener or persistent power changes."""
import ctypes
import ipaddress
import os
from pathlib import Path
import socket
import subprocess
import sys
import tkinter as tk
from tkinter import messagebox
import winreg


LAUNCHER = Path(os.environ["LOCALAPPDATA"]) / "Wii Party Launcher/wp-launcher.exe"
HIDDEN = subprocess.CREATE_NO_WINDOW


def running(exe):
    result = subprocess.check_output(["tasklist.exe", "/fi", f"imagename eq {exe}", "/fo",
                                      "csv", "/nh"], creationflags=HIDDEN)
    return f'"{exe.lower()}"'.encode() in result.lower()


def host_addresses():
    result = subprocess.check_output(["netstat.exe","-ano"],creationflags=HIDDEN)
    rows = [line.split() for line in result.decode(errors="replace").splitlines()]
    tcp = {r[-1] for r in rows if len(r)>=5 and r[0]=="TCP" and r[1].endswith(":27036")}
    addresses = []
    for r in rows:
        if len(r)<4 or r[0]!="UDP" or r[-1] not in tcp or not r[1].endswith(":27036"):
            continue
        host = r[1].rsplit(":",1)[0]
        try:
            ip = ipaddress.IPv4Address(host)
        except ValueError:
            continue
        if ip.is_private and not (ip.is_loopback or ip.is_unspecified or ip.is_link_local):
            addresses.append(host)
    return addresses


def ensure_apps():
    if not running("steam.exe"):
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER,r"Software\Valve\Steam") as key:
            steam = Path(winreg.QueryValueEx(key,"SteamExe")[0])
        subprocess.Popen([steam,"-silent"],cwd=steam.parent)
    if not running("Dolphin.exe") and not running("wp-launcher.exe"):
        subprocess.Popen([LAUNCHER],cwd=LAUNCHER.parent)


def main():
    if "--check" in sys.argv:
        print("Host",socket.gethostname(),"Steam",running("steam.exe"),
              "LAN",host_addresses(),"Launcher",LAUNCHER.is_file())
        return
    root = tk.Tk()
    root.title("Wii Party X | Bed Mode")
    root.configure(bg="#142444")
    root.resizable(False,False)
    def label(text,size,color):
        widget=tk.Label(root,text=text,font=("Segoe UI",size),bg="#142444",fg=color)
        widget.pack(padx=24,pady=6)
        return widget
    label("Wii Party X   /   Bed Mode",17,"white")
    status=label("Checking Steam Remote Play…",12,"#87ecdf")
    label("Open Steam Link on the laptop and select this PC.\nKeep the Wii Remote connected here.",11,"white")
    label("Close this window to restore normal sleep.",10,"#bfceed")
    def refresh():
        ips = host_addresses()
        status.config(text=(socket.gethostname()+"   •   "+", ".join(ips)) if ips else
                      "Check Steam > Settings > Remote Play")
        root.after(10000,refresh)
    keep_awake = ctypes.windll.kernel32.SetThreadExecutionState
    try:
        if "--smoke" not in sys.argv:
            ensure_apps()
        if not keep_awake(0x80000003):
            raise ctypes.WinError()
        refresh()
        if "--smoke" in sys.argv:
            root.withdraw()
            root.after(100,root.destroy)
        root.mainloop()
    except Exception as error:
        if "--smoke" in sys.argv:
            raise
        messagebox.showerror("Bed Mode",str(error))
    finally:
        keep_awake(0x80000000)


if __name__=="__main__":
    main()
