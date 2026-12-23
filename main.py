import os
import sys
import ctypes
import shutil
import winreg
import subprocess
import webbrowser
import tkinter as tk
from tkinter import messagebox
import psutil
import webview

APP_NAME = "proAi Optimizer"

def check_webview2():
    keys = [
        (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}"),
        (winreg.HKEY_CURRENT_USER, r"Software\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}")
    ]
    for root, path in keys:
        try:
            with winreg.OpenKey(root, path) as k:
                ver = winreg.QueryValueEx(k, "pv")[0]
                if ver and ver != "0.0.0.0":
                    return True
        except Exception:
            pass
    r = tk.Tk()
    r.withdraw()
    if messagebox.askyesno(APP_NAME, "Для работы интерфейса требуется Microsoft Edge WebView2 Runtime.\nОткрыть страницу загрузки (1.7 МБ)?"):
        webbrowser.open("https://microsoft.com")
    r.destroy()
    return False

HTML_UI = r"""<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="UTF-8">
<style>
  * { box-sizing: border-box; margin: 0; padding: 0; user-select: none; font-family: 'Segoe UI', system-ui, sans-serif; }
  html, body { width: 100%; height: 100%; overflow: hidden; background: #07080F; color: #F8FAFC; }
  .window {
    position: relative; width: 100%; height: 100%; overflow: hidden;
    background: radial-gradient(circle at 12% 10%, rgba(168, 85, 247, 0.32) 0%, transparent 45%),
                radial-gradient(circle at 88% 90%, rgba(0, 240, 255, 0.25) 0%, transparent 50%),
                linear-gradient(165deg, #090A14 0%, #0E1122 55%, #07080F 100%);
    border: 1px solid rgba(0, 240, 255, 0.35);
    display: flex; flex-direction: column; padding: 14px 18px 14px;
  }
  .header { display: flex; justify-content: space-between; align-items: center; height: 32px; margin-bottom: 10px; }
  .brand { display: flex; align-items: center; gap: 8px; font-weight: 800; font-size: 15px; }
  .brand span {
    background: linear-gradient(90deg, #00F0FF, #C084FC);
    -webkit-background-clip: text; -webkit-text-fill-color: transparent;
  }
  .badge-admin {
    font-size: 9px; font-weight: 800; padding: 2px 7px; border-radius: 7px;
    background: rgba(0, 240, 255, 0.14); color: #00F0FF; border: 1px solid rgba(0, 240, 255, 0.38);
  }
  .win-btns { display: flex; gap: 6px; }
  .wbtn {
    width: 26px; height: 26px; border-radius: 50%; border: 1px solid rgba(255,255,255,0.14);
    background: rgba(255,255,255,0.06); color: #94A3B8; cursor: pointer; font-size: 11px;
    display: flex; align-items: center; justify-content: center; transition: 0.2s;
  }
  .wbtn:hover { background: rgba(0, 240, 255, 0.25); color: #FFF; }
  .wbtn.close:hover { background: #EF4444; border-color: #EF4444; }
  .tabs {
    display: grid; grid-template-columns: repeat(5, 1fr); gap: 5px; margin-bottom: 10px;
    background: rgba(15, 18, 34, 0.78); padding: 4px; border-radius: 14px;
    border: 1px solid rgba(168, 85, 247, 0.28);
  }
  .tab {
    padding: 7px 2px; border-radius: 10px; border: 1px solid transparent; background: transparent;
    color: #94A3B8; font-size: 10.5px; font-weight: 700; cursor: pointer; transition: 0.2s;
  }
  .tab:hover { color: #FFF; }
  .tab.active {
    background: linear-gradient(135deg, rgba(0, 240, 255, 0.22), rgba(168, 85, 247, 0.3));
    color: #00F0FF; border-color: rgba(0, 240, 255, 0.4); box-shadow: 0 0 12px rgba(0, 240, 255, 0.22);
  }
  .tab.rust.active {
    background: linear-gradient(135deg, rgba(249, 115, 22, 0.28), rgba(239, 68, 68, 0.28));
    color: #FB923C; border-color: rgba(251, 146, 60, 0.45); box-shadow: 0 0 12px rgba(249, 115, 22, 0.25);
  }
  .page { display: none; flex-direction: column; gap: 9px; flex: 1; }
  .page.active { display: flex; }
  .card {
    --mx: 50%; --my: 50%; position: relative; padding: 11px 14px; border-radius: 16px;
    background: linear-gradient(145deg, rgba(22, 26, 48, 0.72), rgba(13, 16, 30, 0.65));
    border: 1px solid rgba(168, 85, 247, 0.26); box-shadow: 0 6px 20px rgba(0, 0, 0, 0.4);
  }
  .card::before {
    content: ""; position: absolute; inset: 0; border-radius: 16px; pointer-events: none; opacity: 0;
    background: radial-gradient(180px circle at var(--mx) var(--my), rgba(0, 240, 255, 0.14), transparent 70%);
    transition: opacity 0.2s;
  }
  .card:hover::before { opacity: 1; }
  .metrics { display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; }
  .mbox {
    background: rgba(10, 12, 24, 0.72); border: 1px solid rgba(0, 240, 255, 0.2);
    border-radius: 14px; padding: 9px 6px; text-align: center;
  }
  .mval { font-size: 17px; font-weight: 800; color: #00F0FF; text-shadow: 0 0 10px rgba(0, 240, 255, 0.4); }
  .mlbl { font-size: 9.5px; color: #94A3B8; margin-top: 2px; font-weight: 600; }
  .row { display: flex; justify-content: space-between; align-items: center; gap: 10px; }
  .r-title { font-size: 12px; font-weight: 700; color: #F1F5F9; }
  .r-desc { font-size: 10px; color: #94A3B8; margin-top: 2px; }
  .switch { position: relative; width: 42px; height: 22px; flex-shrink: 0; cursor: pointer; }
  .switch input { opacity: 0; width: 0; height: 0; }
  .slider {
    position: absolute; inset: 0; border-radius: 22px; background: rgba(15, 23, 42, 0.88);
    border: 1px solid rgba(148, 163, 184, 0.3); transition: 0.25s;
  }
  .slider:before {
    content: ""; position: absolute; width: 16px; height: 16px; left: 2px; top: 2px;
    border-radius: 50%; background: #CBD5E1; transition: 0.25s;
  }
  input:checked + .slider {
    background: linear-gradient(90deg, #00F0FF, #A855F7); border-color: #00F0FF;
    box-shadow: 0 0 12px rgba(0, 240, 255, 0.45);
  }
  input:checked + .slider:before { transform: translateX(20px); background: #07080F; }
  .nbtn {
    width: 100%; height: 34px; border-radius: 13px; border: 1px solid rgba(0, 240, 255, 0.38);
    background: linear-gradient(135deg, rgba(0, 240, 255, 0.2), rgba(168, 85, 247, 0.28));
    color: #F8FAFC; font-size: 11.5px; font-weight: 700; cursor: pointer; transition: 0.2s;
  }
  .nbtn:hover { background: linear-gradient(135deg, #00F0FF, #A855F7); color: #05070E; box-shadow: 0 0 15px rgba(0, 240, 255, 0.45); }
  .nbtn.rust-btn {
    border-color: rgba(251, 146, 60, 0.5);
    background: linear-gradient(135deg, rgba(249, 115, 22, 0.28), rgba(239, 68, 68, 0.28));
    color: #FFEDD5;
  }
  .nbtn.rust-btn:hover { background: linear-gradient(135deg, #F97316, #EF4444); color: #FFF; box-shadow: 0 0 16px rgba(249, 115, 22, 0.5); }
  .nbtn.warn { border-color: rgba(244, 63, 94, 0.45); background: rgba(244, 63, 94, 0.15); color: #FDA4AF; }
  .nbtn.warn:hover { background: #F43F5E; color: #FFF; }
  .status-bar {
    margin-top: auto; padding: 7px 12px; border-radius: 11px;
    background: rgba(10, 12, 24, 0.8); border: 1px solid rgba(0, 240, 255, 0.22);
    font-size: 10.5px; color: #00F0FF; text-align: center; font-weight: 600;
  }
</style>
</head>
<body>
<div class="window">
  <div class="header pywebview-drag-region">
    <div class="brand">
      <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="#00F0FF" stroke-width="2.3" stroke-linecap="round">
        <polygon points="13 2 3 14 12 14 11 22 21 10 12 10 13 2"/>
      </svg>
      <span>proAi Optimizer</span>
      <div class="badge-admin" id="adm-tag">ADMIN</div>
    </div>
    <div class="win-btns">
      <button class="wbtn" onclick="pywebview.api.minimize()">—</button>
      <button class="wbtn close" onclick="pywebview.api.close_app()">✕</button>
    </div>
  </div>

  <div class="tabs">
    <button class="tab active" onclick="openTab('fps', this)">FPS</button>
    <button class="tab rust" onclick="openTab('rust', this)">Rust Boost</button>
    <button class="tab" onclick="openTab('clean', this)">Очистка</button>
    <button class="tab" onclick="openTab('sys', this)">Службы</button>
    <button class="tab" onclick="openTab('net', this)">Сеть</button>
  </div>

  <div class="page active" id="page-fps">
    <div class="metrics">
      <div class="mbox"><div class="mval" id="m-cpu">0%</div><div class="mlbl">CPU</div></div>
      <div class="mbox"><div class="mval" id="m-ram">0%</div><div class="mlbl">RAM</div></div>
      <div class="mbox"><div class="mval" id="m-disk">0 ГБ</div><div class="mlbl">Диск C:</div></div>
    </div>

    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Максимальная производительность</div>
          <div class="r-desc">Схема питания без парковки ядер CPU</div>
        </div>
        <button class="nbtn" style="width:105px;height:28px;" onclick="runAction('power')">Включить</button>
      </div>
    </div>

    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Приоритет игр (MMCSS / GPU)</div>
          <div class="r-desc">SystemResponsiveness=0 и высокий приоритет GPU</div>
        </div>
        <label class="switch"><input type="checkbox" id="tw_mmcss" onchange="toggleTweak('mmcss', this.checked)"><span class="slider"></span></label>
      </div>
    </div>

    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Отключить Xbox Game DVR</div>
          <div class="r-desc">Убирает фоновую запись и микрофризы</div>
        </div>
        <label class="switch"><input type="checkbox" id="tw_gamedvr" onchange="toggleTweak('gamedvr', this.checked)"><span class="slider"></span></label>
      </div>
    </div>

    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Мгновенный отклик меню (0 мс)</div>
          <div class="r-desc">Убирает системную задержку интерфейса</div>
        </div>
        <label class="switch"><input type="checkbox" id="tw_menu" onchange="toggleTweak('menu', this.checked)"><span class="slider"></span></label>
      </div>
    </div>

    <button class="nbtn" onclick="runAction('boost_all')">Применить весь FPS-пакет в 1 клик</button>
  </div>

  <div class="page" id="page-rust">
    <div class="card" style="border-color: rgba(251, 146, 60, 0.38);">
      <div class="row">
        <div>
          <div class="r-title" style="color:#FDBA74;">Высокий приоритет RustClient.exe</div>
          <div class="r-desc">Фиксирует высокий приоритет CPU и I/O в реестре</div>
        </div>
        <label class="switch"><input type="checkbox" id="tw_rust_prio" onchange="toggleTweak('rust_prio', this.checked)"><span class="slider"></span></label>
      </div>
    </div>

    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Снизить Input Lag (Dynamic Tick)</div>
          <div class="r-desc">Стабилизирует таймеры ядра Windows (bcdedit)</div>
        </div>
        <label class="switch"><input type="checkbox" id="tw_dtick" onchange="toggleTweak('dtick', this.checked)"><span class="slider"></span></label>
      </div>
    </div>

    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Очистка кэша ОЗУ (RAM Cleaner)</div>
          <div class="r-desc">Выгружает мусор памяти против утечек в Rust</div>
        </div>
        <button class="nbtn rust-btn" style="width:105px;height:28px;" onclick="runAction('ram_clean')">Очистить</button>
      </div>
    </div>

    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Киберспорт-конфиг client.cfg</div>
          <div class="r-desc">Автонастройка gc.buffer и FPS (с бэкапом старого)</div>
        </div>
        <button class="nbtn rust-btn" style="width:105px;height:28px;" onclick="runAction('rust_cfg')">Применить</button>
      </div>
    </div>
  </div>
  <div class="page" id="page-clean">
    <div class="card" style="text-align:center; padding: 16px;">
      <div class="mlbl">Найдено временных файлов и кэша</div>
      <div class="mval" id="junk-size" style="font-size:26px; margin:5px 0;">0.0 МБ</div>
      <div style="display:flex; gap:8px; margin-top:8px;">
        <button class="nbtn" onclick="scanJunk()">Сканировать</button>
        <button class="nbtn warn" onclick="cleanJunk()">Очистить мусор</button>
      </div>
    </div>

    <div class="card">
      <div class="r-title">Безопасная очистка включает:</div>
      <div class="r-desc" style="margin-top:5px; line-height:1.45;">
        • Временные файлы пользователя (%TEMP%)<br>
        • Системный кэш Windows (C:\Windows\Temp)<br>
        • Устаревшие файлы предзагрузки (Prefetch)
      </div>
    </div>

    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Точка восстановления системы</div>
          <div class="r-desc">Резервный снимок Windows перед настройкой</div>
        </div>
        <button class="nbtn" style="width:105px;height:28px;" onclick="runAction('restore')">Создать</button>
      </div>
    </div>
  </div>

  <div class="page" id="page-sys">
    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Отключить телеметрию Windows</div>
          <div class="r-desc">Останавливает службу сбора данных DiagTrack</div>
        </div>
        <label class="switch"><input type="checkbox" id="tw_telem" onchange="toggleTweak('telem', this.checked)"><span class="slider"></span></label>
      </div>
    </div>

    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Отключить индексацию поиска</div>
          <div class="r-desc">Снижает фоновую нагрузку на диск (WSearch)</div>
        </div>
        <label class="switch"><input type="checkbox" id="tw_search" onchange="toggleTweak('search', this.checked)"><span class="slider"></span></label>
      </div>
    </div>

    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Отключить прозрачность и рекламу</div>
          <div class="r-desc">Убирает блюр окон и рекламный ID системы</div>
        </div>
        <label class="switch"><input type="checkbox" id="tw_trans" onchange="toggleTweak('trans', this.checked)"><span class="slider"></span></label>
      </div>
    </div>

    <button class="nbtn warn" onclick="runAction('reset_all')">Вернуть все настройки Windows по умолчанию</button>
  </div>

  <div class="page" id="page-net">
    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Игровой пинг (TCPNoDelay + Throttling)</div>
          <div class="r-desc">Убирает задержку пакетов и сетевой троттлинг</div>
        </div>
        <label class="switch"><input type="checkbox" id="tw_tcp" onchange="toggleTweak('tcp', this.checked)"><span class="slider"></span></label>
      </div>
    </div>

    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Очистка кэша DNS</div>
          <div class="r-desc">Сбрасывает устаревшие маршруты (flushdns)</div>
        </div>
        <button class="nbtn" style="width:105px;height:28px;" onclick="runAction('dns')">Сбросить</button>
      </div>
    </div>

    <div class="card">
      <div class="row">
        <div>
          <div class="r-title">Сброс сетевого стека Winsock</div>
          <div class="r-desc">Лечит скачки пинга и обрывы соединения</div>
        </div>
        <button class="nbtn" style="width:105px;height:28px;" onclick="runAction('winsock')">Обновить</button>
      </div>
    </div>
  </div>

  <div class="status-bar" id="status">Готов к работе · proAi Optimizer</div>
</div>

<script>
  document.querySelectorAll('.card').forEach(c => {
    c.addEventListener('mousemove', e => {
      const r = c.getBoundingClientRect();
      c.style.setProperty('--mx', (e.clientX - r.left) + 'px');
      c.style.setProperty('--my', (e.clientY - r.top) + 'px');
    });
  });

  function setStatus(msg) { document.getElementById('status').textContent = msg; }

  function openTab(id, btn) {
    document.querySelectorAll('.tab').forEach(t => t.classList.remove('active'));
    document.querySelectorAll('.page').forEach(p => p.classList.remove('active'));
    btn.classList.add('active');
    document.getElementById('page-' + id).classList.add('active');
    if (id === 'clean') scanJunk();
  }

  async function toggleTweak(name, state) {
    setStatus('Применение твика...');
    setStatus(await pywebview.api.set_tweak(name, state));
  }

  async function runAction(act) {
    setStatus('Выполнение операции...');
    const res = await pywebview.api.run_action(act);
    setStatus(res);
    if (act === 'reset_all' || act === 'boost_all') loadStates();
  }

  async function scanJunk() {
    setStatus('Сканирование...');
    const mb = await pywebview.api.scan_junk();
    document.getElementById('junk-size').textContent = mb + ' МБ';
    setStatus('Сканирование завершено');
  }

  async function cleanJunk() {
    setStatus('Очистка...');
    const res = await pywebview.api.clean_junk();
    document.getElementById('junk-size').textContent = '0.0 МБ';
    setStatus(res);
  }

  async function loadStates() {
    const st = await pywebview.api.get_states();
    document.getElementById('adm-tag').textContent = st.is_admin ? 'ADMIN' : 'USER MODE';
    for (const [k, v] of Object.entries(st.tweaks)) {
      const el = document.getElementById('tw_' + k);
      if (el) el.checked = v;
    }
  }

  async function updateMetrics() {
    const m = await pywebview.api.get_metrics();
    document.getElementById('m-cpu').textContent = m.cpu + '%';
    document.getElementById('m-ram').textContent = m.ram + '%';
    document.getElementById('m-disk').textContent = m.disk + ' ГБ';
  }

  window.addEventListener('pywebviewready', () => {
    loadStates();
    updateMetrics();
    setInterval(updateMetrics, 1500);
  });
</script>
</body>
</html>
"""
class OptimizerApi:
    def __init__(self):
        self.window = None

    def is_admin(self):
        try:
            return bool(ctypes.windll.shell32.IsUserAnAdmin())
        except Exception:
            return False

    def reg_get(self, root, path, name, default=None):
        try:
            with winreg.OpenKey(root, path, 0, winreg.KEY_READ) as k:
                return winreg.QueryValueEx(k, name)[0]
        except Exception:
            return default

    def reg_set(self, root, path, name, val, vtype=winreg.REG_DWORD):
        try:
            with winreg.CreateKey(root, path) as k:
                winreg.SetValueEx(k, name, 0, vtype, val)
            return True
        except Exception:
            return False

    def run_cmd(self, cmd):
        subprocess.run(cmd, shell=True, creationflags=0x08000000, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def get_metrics(self):
        cpu = int(psutil.cpu_percent(interval=None))
        ram = int(psutil.virtual_memory().percent)
        disk = round(psutil.disk_usage("C:\\").free / (1024 ** 3), 1)
        return {"cpu": cpu, "ram": ram, "disk": disk}

    def get_states(self):
        gamedvr = self.reg_get(winreg.HKEY_CURRENT_USER, r"System\GameConfigStore", "GameDVR_Enabled", 1) == 0
        menu = self.reg_get(winreg.HKEY_CURRENT_USER, r"Control Panel\Desktop", "MenuShowDelay", "400") == "0"
        trans = self.reg_get(winreg.HKEY_CURRENT_USER, r"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize", "EnableTransparency", 1) == 0
        telem = self.reg_get(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Policies\Microsoft\Windows\DataCollection", "AllowTelemetry", 1) == 0
        tcp = self.reg_get(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Microsoft\MSMQ\Parameters", "TCPNoDelay", 0) == 1
        search = self.reg_get(winreg.HKEY_LOCAL_MACHINE, r"SYSTEM\CurrentControlSet\Services\WSearch", "Start", 2) == 4
        mmcss = self.reg_get(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile", "SystemResponsiveness", 20) == 0
        rust_prio = self.reg_get(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\RustClient.exe\PerfOptions", "CpuPriorityClass", 2) == 3
        return {
            "is_admin": self.is_admin(),
            "tweaks": {
                "gamedvr": gamedvr, "menu": menu, "trans": trans, "telem": telem,
                "search": search, "tcp": tcp, "mmcss": mmcss, "rust_prio": rust_prio, "dtick": False
            }
        }

    def set_tweak(self, name, enabled):
        if name == "gamedvr":
            self.reg_set(winreg.HKEY_CURRENT_USER, r"System\GameConfigStore", "GameDVR_Enabled", 0 if enabled else 1)
            self.reg_set(winreg.HKEY_CURRENT_USER, r"SOFTWARE\Microsoft\Windows\CurrentVersion\GameDVR", "AppCaptureEnabled", 0 if enabled else 1)
            return "Xbox Game DVR " + ("отключён" if enabled else "включён")
        elif name == "menu":
            self.reg_set(winreg.HKEY_CURRENT_USER, r"Control Panel\Desktop", "MenuShowDelay", "0" if enabled else "400", winreg.REG_SZ)
            return "Задержка меню " + ("убрана (0 мс)" if enabled else "восстановлена")
        elif name == "trans":
            self.reg_set(winreg.HKEY_CURRENT_USER, r"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize", "EnableTransparency", 0 if enabled else 1)
            self.reg_set(winreg.HKEY_CURRENT_USER, r"Software\Microsoft\Windows\CurrentVersion\AdvertisingInfo", "Enabled", 0 if enabled else 1)
            return "Прозрачность и реклама " + ("отключены" if enabled else "включены")
        elif name == "telem":
            self.reg_set(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Policies\Microsoft\Windows\DataCollection", "AllowTelemetry", 0 if enabled else 1)
            self.run_cmd("sc stop DiagTrack" if enabled else "sc config DiagTrack start= auto")
            return "Телеметрия Windows " + ("отключена" if enabled else "восстановлена")
        elif name == "search":
            self.run_cmd("sc config WSearch start= disabled && sc stop WSearch" if enabled else "sc config WSearch start= delayed-auto && sc start WSearch")
            return "Индексация поиска " + ("отключена" if enabled else "включена")
        elif name == "tcp":
            self.reg_set(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Microsoft\MSMQ\Parameters", "TCPNoDelay", 1 if enabled else 0)
            self.reg_set(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile", "NetworkThrottlingIndex", 0xFFFFFFFF if enabled else 10)
            return "Оптимизация игрового пинга " + ("включена" if enabled else "отключена")
        elif name == "mmcss":
            gpath = r"SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile\Tasks\Games"
            self.reg_set(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile", "SystemResponsiveness", 0 if enabled else 20)
            self.reg_set(winreg.HKEY_LOCAL_MACHINE, gpath, "GPU Priority", 8 if enabled else 2)
            self.reg_set(winreg.HKEY_LOCAL_MACHINE, gpath, "Priority", 6 if enabled else 2)
            return "Игровой приоритет MMCSS " + ("активирован" if enabled else "сброшен")
        elif name == "rust_prio":
            rpath = r"SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\RustClient.exe\PerfOptions"
            self.reg_set(winreg.HKEY_LOCAL_MACHINE, rpath, "CpuPriorityClass", 3 if enabled else 2)
            self.reg_set(winreg.HKEY_LOCAL_MACHINE, rpath, "IoPriority", 3 if enabled else 2)
            return "Приоритет RustClient.exe " + ("установлен на Высокий" if enabled else "сброшен")
        elif name == "dtick":
            self.run_cmd("bcdedit /set disabledynamictick yes" if enabled else "bcdedit /deletevalue disabledynamictick")
            return "Dynamic Tick " + ("отключён (нужен ребут ПК)" if enabled else "восстановлен")
        return "Параметр обновлён"
    def optimize_rust_cfg(self):
        candidates = [
            r"C:\Program Files (x86)\Steam\steamapps\common\Rust\cfg\client.cfg",
            r"D:\SteamLibrary\steamapps\common\Rust\cfg\client.cfg",
            r"E:\SteamLibrary\steamapps\common\Rust\cfg\client.cfg"
        ]
        target = next((p for p in candidates if os.path.exists(p)), None)
        if not target:
            return "Папка Rust не найдена (проверь путь Steam)"
        try:
            shutil.copy2(target, target + ".bak")
            ram_gb = psutil.virtual_memory().total / (1024 ** 3)
            gc_val = "4096" if ram_gb >= 15 else "2048"
            tweaks = [
                f'gc.buffer "{gc_val}"', 'graphics.shadowmode "0"', 'graphics.shadowcascades "0"',
                'effects.motionblur "False"', 'effects.antialiasing "0"', 'graphics.grassshadows "False"'
            ]
            with open(target, "a", encoding="utf-8") as f:
                f.write("\n// proAi Optimizer Rust Preset\n" + "\n".join(tweaks) + "\n")
            return f"Конфиг Rust обновлён (gc.buffer {gc_val}), бэкап сохранен!"
        except Exception:
            return "Ошибка записи client.cfg (закрой Rust перед правкой)"

    def clean_ram(self):
        freed = 0
        psapi = ctypes.windll.psapi
        kernel32 = ctypes.windll.kernel32
        for proc in psutil.process_iter(["pid", "memory_info"]):
            try:
                before = proc.info["memory_info"].rss
                h = kernel32.OpenProcess(0x001F0FFF, False, proc.info["pid"])
                if h:
                    psapi.EmptyWorkingSet(h)
                    kernel32.CloseHandle(h)
                    after = proc.memory_info().rss
                    if before > after:
                        freed += (before - after)
            except Exception:
                pass
        return f"ОЗУ очищена! Освобождено ~{round(freed / (1024 * 1024), 1)} МБ"

    def run_action(self, act):
        if act == "power":
            self.run_cmd("powercfg -duplicatescheme e9a42b02-d5df-448d-aa00-03f14749eb61")
            self.run_cmd("powercfg -setactive e9a42b02-d5df-448d-aa00-03f14749eb61")
            return "Схема «Максимальная производительность» активна!"
        elif act == "boost_all":
            self.run_action("power")
            for k in ("mmcss", "gamedvr", "menu", "tcp", "rust_prio"):
                self.set_tweak(k, True)
            return "Весь FPS-пакет успешно применён!"
        elif act == "ram_clean":
            return self.clean_ram()
        elif act == "rust_cfg":
            return self.optimize_rust_cfg()
        elif act == "dns":
            self.run_cmd("ipconfig /flushdns")
            return "Кэш DNS успешно очищен!"
        elif act == "winsock":
            self.run_cmd("netsh winsock reset")
            return "Winsock обновлён (рекомендуется перезагрузка ПК)"
        elif act == "restore":
            self.run_cmd('powershell.exe -Command "Checkpoint-Computer -Description \'proAi_Optimizer\' -RestorePointType \'MODIFY_SETTINGS\'"')
            return "Запрос на точку восстановления выполнен"
        elif act == "reset_all":
            for k in ("gamedvr", "menu", "trans", "telem", "search", "tcp", "mmcss", "rust_prio", "dtick"):
                self.set_tweak(k, False)
            return "Все твики возвращены к стандартам Windows"
        return "Готово"

    def get_junk_dirs(self):
        dirs = [os.environ.get("TEMP", ""), r"C:\Windows\Temp", r"C:\Windows\Prefetch"]
        return [d for d in dirs if d and os.path.exists(d)]

    def scan_junk(self):
        total = 0
        for d in self.get_junk_dirs():
            for root, _, files in os.walk(d):
                for f in files:
                    try:
                        total += os.path.getsize(os.path.join(root, f))
                    except Exception:
                        pass
        return round(total / (1024 * 1024), 1)

    def clean_junk(self):
        freed = 0
        for d in self.get_junk_dirs():
            for item in os.listdir(d):
                p = os.path.join(d, item)
                try:
                    if os.path.isfile(p) or os.path.islink(p):
                        sz = os.path.getsize(p)
                        os.unlink(p)
                        freed += sz
                    elif os.path.isdir(p):
                        shutil.rmtree(p, ignore_errors=True)
                except Exception:
                    pass
        return f"Очищено ~{round(freed / (1024 * 1024), 1)} МБ мусора!"

    def minimize(self):
        if self.window:
            self.window.minimize()

    def close_app(self):
        if self.window:
            self.window.destroy()

if __name__ == "__main__":
    if check_webview2():
        psutil.cpu_percent(interval=None)
        api = OptimizerApi()
        win = webview.create_window(
            APP_NAME, html=HTML_UI, js_api=api,
            width=450, height=560, resizable=False, frameless=True
        )
        api.window = win
        webview.start()
