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
  .app {
    display: flex; width: 100%; height: 100%;
    background: radial-gradient(circle at 85% 15%, rgba(168, 85, 247, 0.22) 0%, transparent 45%),
                radial-gradient(circle at 20% 90%, rgba(0, 240, 255, 0.16) 0%, transparent 50%),
                #080911;
    border: 1px solid rgba(0, 240, 255, 0.3);
  }
  .sidebar {
    width: 230px; background: #0C0E1B; border-right: 1px solid rgba(168, 85, 247, 0.22);
    display: flex; flex-direction: column; padding: 20px 14px; flex-shrink: 0;
  }
  .brand { display: flex; align-items: center; gap: 10px; padding: 0 8px 18px; border-bottom: 1px solid rgba(255,255,255,0.07); }
  .brand-name {
    font-size: 18px; font-weight: 800; letter-spacing: 0.4px;
    background: linear-gradient(90deg, #00F0FF, #C084FC);
    -webkit-background-clip: text; -webkit-text-fill-color: transparent;
  }
  .admin-pill {
    margin-top: 10px; padding: 6px 10px; border-radius: 10px; font-size: 11px; font-weight: 700;
    background: rgba(0, 240, 255, 0.1); color: #00F0FF; border: 1px solid rgba(0, 240, 255, 0.28);
    text-align: center;
  }
  .nav { display: flex; flex-direction: column; gap: 6px; margin-top: 18px; }
  .nav-btn {
    display: flex; align-items: center; gap: 11px; padding: 11px 14px; border-radius: 12px;
    border: 1px solid transparent; background: transparent; color: #94A3B8;
    font-size: 13px; font-weight: 600; cursor: pointer; text-align: left; transition: background 0.15s, color 0.15s;
  }
  .nav-btn:hover { background: rgba(255, 255, 255, 0.05); color: #F8FAFC; }
  .nav-btn.active {
    background: linear-gradient(90deg, rgba(0, 240, 255, 0.18), rgba(168, 85, 247, 0.18));
    color: #00F0FF; border-color: rgba(0, 240, 255, 0.35);
  }
  .nav-btn.rust.active {
    background: linear-gradient(90deg, rgba(249, 115, 22, 0.22), rgba(239, 68, 68, 0.18));
    color: #FB923C; border-color: rgba(251, 146, 60, 0.4);
  }
  .side-footer { margin-top: auto; display: flex; flex-direction: column; gap: 8px; }
  .main { flex: 1; display: flex; flex-direction: column; padding: 16px 24px 18px; overflow: hidden; }
  .topbar { display: flex; justify-content: space-between; align-items: center; height: 34px; margin-bottom: 14px; }
  .page-title { font-size: 18px; font-weight: 800; color: #F8FAFC; }
  .win-btns { display: flex; gap: 8px; }
  .wbtn {
    width: 30px; height: 30px; border-radius: 50%; border: 1px solid rgba(255,255,255,0.14);
    background: #131629; color: #94A3B8; cursor: pointer; font-size: 12px;
    display: flex; align-items: center; justify-content: center;
  }
  .wbtn:hover { background: #1E2442; color: #FFF; }
  .wbtn.close:hover { background: #EF4444; border-color: #EF4444; }
  .page { display: none; flex-direction: column; gap: 14px; flex: 1; }
  .page.active { display: flex; }
  .metrics { display: grid; grid-template-columns: repeat(3, 1fr); gap: 14px; }
  .mbox {
    background: #101324; border: 1px solid rgba(0, 240, 255, 0.22);
    border-radius: 16px; padding: 14px 16px;
  }
  .m-top { display: flex; justify-content: space-between; align-items: baseline; gap: 6px; margin-bottom: 8px; }
  .mlbl { font-size: 11.5px; color: #94A3B8; font-weight: 700; white-space: nowrap; }
  .mval { font-size: 19px; font-weight: 800; color: #00F0FF; white-space: nowrap; }
  .bar-bg { width: 100%; height: 6px; border-radius: 6px; background: #1B203A; overflow: hidden; }
  .bar-fill { height: 100%; width: 0%; border-radius: 6px; background: linear-gradient(90deg, #00F0FF, #A855F7); transition: width 0.4s; }
  .grid2 { display: grid; grid-template-columns: repeat(2, 1fr); gap: 12px; }
  .card {
    padding: 16px 18px; border-radius: 16px; background: #111426;
    border: 1px solid rgba(168, 85, 247, 0.24); display: flex; flex-direction: column; justify-content: space-between;
  }
  .card:hover { border-color: rgba(0, 240, 255, 0.45); }
  .row { display: flex; justify-content: space-between; align-items: center; gap: 12px; }
  .r-title { font-size: 13.5px; font-weight: 700; color: #F1F5F9; }
  .r-desc { font-size: 11.5px; color: #94A3B8; margin-top: 4px; line-height: 1.35; }
  .switch { position: relative; width: 46px; height: 24px; flex-shrink: 0; cursor: pointer; }
  .switch input { opacity: 0; width: 0; height: 0; }
  .slider {
    position: absolute; inset: 0; border-radius: 24px; background: #1C213B;
    border: 1px solid rgba(148, 163, 184, 0.3); transition: 0.2s;
  }
  .slider:before {
    content: ""; position: absolute; width: 18px; height: 18px; left: 2px; top: 2px;
    border-radius: 50%; background: #CBD5E1; transition: 0.2s;
  }
  input:checked + .slider { background: linear-gradient(90deg, #00F0FF, #A855F7); border-color: #00F0FF; }
  input:checked + .slider:before { transform: translateX(22px); background: #07080F; }
  .nbtn {
    width: 100%; height: 38px; border-radius: 12px; border: 1px solid rgba(0, 240, 255, 0.38);
    background: linear-gradient(135deg, rgba(0, 240, 255, 0.18), rgba(168, 85, 247, 0.24));
    color: #F8FAFC; font-size: 12.5px; font-weight: 700; cursor: pointer;
  }
  .nbtn:hover { background: linear-gradient(135deg, #00F0FF, #A855F7); color: #05070E; }
  .nbtn.rust-btn {
    border-color: rgba(251, 146, 60, 0.5);
    background: linear-gradient(135deg, rgba(249, 115, 22, 0.26), rgba(239, 68, 68, 0.24));
    color: #FFEDD5;
  }
  .nbtn.rust-btn:hover { background: linear-gradient(135deg, #F97316, #EF4444); color: #FFF; }
  .nbtn.warn { border-color: rgba(244, 63, 94, 0.45); background: rgba(244, 63, 94, 0.15); color: #FDA4AF; }
  .nbtn.warn:hover { background: #F43F5E; color: #FFF; }
  .status-bar {
    margin-top: auto; padding: 10px 16px; border-radius: 12px;
    background: #0D1020; border: 1px solid rgba(0, 240, 255, 0.22);
    font-size: 12px; color: #00F0FF; font-weight: 600; display: flex; justify-content: space-between;
  }
</style>
</head>
<body>
<div class="app">
  <div class="sidebar">
    <div class="brand pywebview-drag-region">
      <svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="#00F0FF" stroke-width="2.4" stroke-linecap="round">
        <polygon points="13 2 3 14 12 14 11 22 21 10 12 10 13 2"/>
      </svg>
      <div class="brand-name">proAi Optimizer</div>
    </div>
    <div class="admin-pill" id="adm-tag">ПРОВЕРКА ПРАВ...</div>

    <div class="nav">
      <button class="nav-btn active" onclick="openTab('fps', 'FPS и Производительность', this)">
        <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2"><path d="M13 2L3 14h9l-1 8 10-12h-9l1-8z"/></svg>
        FPS и Игры
      </button>
      <button class="nav-btn rust" onclick="openTab('rust', 'Rust Boost & Input Lag', this)">
        <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2"><circle cx="12" cy="12" r="10"/><path d="M12 8v4l3 3"/></svg>
        Rust Boost
      </button>
      <button class="nav-btn" onclick="openTab('clean', 'Очистка системы и Кэш', this)">
        <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2"><polyline points="3 6 5 6 21 6"/><path d="M19 6l-1 14H6L5 6"/><path d="M10 11v6M14 11v6"/></svg>
        Очистка мусора
      </button>
      <button class="nav-btn" onclick="openTab('sys', 'Приватность и Службы', this)">
        <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2"><path d="M12 22s8-4 8-10V5l-8-3-8 3v7c0 6 8 10 8 10z"/></svg>
        Службы Windows
      </button>
      <button class="nav-btn" onclick="openTab('net', 'Сеть и Оптимизация пинга', this)">
        <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2"><path d="M5 12.55a11 11 0 0 1 14.08 0"/><path d="M8.53 16.11a6 6 0 0 1 6.95 0"/><line x1="12" y1="20" x2="12.01" y2="20"/></svg>
        Сеть и Пинг
      </button>
    </div>

    <div class="side-footer">
      <button class="nbtn" style="height:34px;font-size:11.5px;" onclick="runAction('restore')">Точка восстановления</button>
      <button class="nbtn warn" style="height:34px;font-size:11.5px;" onclick="runAction('reset_all')">Сбросить все твики</button>
    </div>
  </div>

  <div class="main">
    <div class="topbar pywebview-drag-region">
      <div class="page-title" id="p-title">FPS и Производительность</div>
      <div class="win-btns">
        <button class="wbtn" onclick="pywebview.api.minimize()">—</button>
        <button class="wbtn close" onclick="pywebview.api.close_app()">✕</button>
      </div>
    </div>

    <div class="page active" id="page-fps">
      <div class="metrics">
        <div class="mbox">
          <div class="m-top"><span class="mlbl">ПРОЦЕССОР (CPU)</span><span class="mval" id="m-cpu">0%</span></div>
          <div class="bar-bg"><div class="bar-fill" id="b-cpu"></div></div>
        </div>
        <div class="mbox">
          <div class="m-top"><span class="mlbl">ПАМЯТЬ (RAM)</span><span class="mval" id="m-ram">0%</span></div>
          <div class="bar-bg"><div class="bar-fill" id="b-ram"></div></div>
        </div>
        <div class="mbox">
          <div class="m-top"><span class="mlbl">СВОБОДНО НА C:</span><span class="mval" id="m-disk">0 ГБ</span></div>
          <div class="bar-bg"><div class="bar-fill" id="b-disk" style="width:65%"></div></div>
        </div>
      </div>

      <div class="grid2">
        <div class="card">
          <div class="row">
            <div>
              <div class="r-title">Максимальная производительность</div>
              <div class="r-desc">Активирует скрытую схему питания без парковки ядер CPU</div>
            </div>
            <button class="nbtn" style="width:105px;height:32px;" onclick="runAction('power')">Включить</button>
          </div>
        </div>

        <div class="card">
          <div class="row">
            <div>
              <div class="r-title">Приоритет игр (MMCSS / GPU)</div>
              <div class="r-desc">SystemResponsiveness=0 и высокий приоритет видеокарты</div>
            </div>
            <label class="switch"><input type="checkbox" id="tw_mmcss" onchange="toggleTweak('mmcss', this.checked)"><span class="slider"></span></label>
          </div>
        </div>

        <div class="card">
          <div class="row">
            <div>
              <div class="r-title">Отключить Xbox Game DVR</div>
              <div class="r-desc">Убирает фоновую запись экрана и статтеры в играх</div>
            </div>
            <label class="switch"><input type="checkbox" id="tw_gamedvr" onchange="toggleTweak('gamedvr', this.checked)"><span class="slider"></span></label>
          </div>
        </div>

        <div class="card">
          <div class="row">
            <div>
              <div class="r-title">Мгновенный отклик меню (0 мс)</div>
              <div class="r-desc">Убирает задержку открытия контекстных меню Windows</div>
            </div>
            <label class="switch"><input type="checkbox" id="tw_menu" onchange="toggleTweak('menu', this.checked)"><span class="slider"></span></label>
          </div>
        </div>
      </div>

      <button class="nbtn" style="height:42px;font-size:13.5px;" onclick="runAction('boost_all')">Применить весь игровой FPS-пакет в 1 клик</button>
    </div>
    <div class="page" id="page-rust">
      <div class="grid2">
        <div class="card" style="border-color: rgba(251, 146, 60, 0.4);">
          <div class="row">
            <div>
              <div class="r-title" style="color:#FDBA74;">Высокий приоритет RustClient.exe</div>
              <div class="r-desc">Фиксирует высокий приоритет CPU и I/O в системном реестре</div>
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
              <div class="r-desc">Мгновенно выгружает мусор памяти против утечек в Rust</div>
            </div>
            <button class="nbtn rust-btn" style="width:110px;height:32px;" onclick="runAction('ram_clean')">Очистить</button>
          </div>
        </div>

        <div class="card">
          <div class="row">
            <div>
              <div class="r-title">Киберспорт-конфиг client.cfg</div>
              <div class="r-desc">Оптимизирует gc.buffer и тени (с автобэкапом старого)</div>
            </div>
            <button class="nbtn rust-btn" style="width:110px;height:32px;" onclick="runAction('rust_cfg')">Применить</button>
          </div>
        </div>
      </div>
    </div>

    <div class="page" id="page-clean">
      <div class="card" style="text-align:center; padding: 24px;">
        <div class="mlbl">НАЙДЕНО ВРЕМЕННЫХ ФАЙЛОВ И КЭША СИСТЕМЫ</div>
        <div class="mval" id="junk-size" style="font-size:34px; margin:8px 0;">0.0 МБ</div>
        <div style="display:flex; gap:12px; max-width:380px; margin:10px auto 0;">
          <button class="nbtn" onclick="scanJunk()">Сканировать заново</button>
          <button class="nbtn warn" onclick="cleanJunk()">Очистить мусор</button>
        </div>
      </div>

      <div class="card">
        <div class="r-title">Какие разделы очищаются безопасно:</div>
        <div class="r-desc" style="margin-top:6px; font-size:12px;">
          • Временные файлы текущего пользователя (%TEMP%)<br>
          • Системный кэш и логи Windows (C:\Windows\Temp)<br>
          • Устаревшие файлы предзагрузки программ (Prefetch)
        </div>
      </div>
    </div>

    <div class="page" id="page-sys">
      <div class="grid2">
        <div class="card">
          <div class="row">
            <div>
              <div class="r-title">Отключить телеметрию Windows</div>
              <div class="r-desc">Останавливает службу фонового сбора данных DiagTrack</div>
            </div>
            <label class="switch"><input type="checkbox" id="tw_telem" onchange="toggleTweak('telem', this.checked)"><span class="slider"></span></label>
          </div>
        </div>

        <div class="card">
          <div class="row">
            <div>
              <div class="r-title">Отключить индексацию поиска</div>
              <div class="r-desc">Снижает фоновую нагрузку на SSD / HDD (WSearch)</div>
            </div>
            <label class="switch"><input type="checkbox" id="tw_search" onchange="toggleTweak('search', this.checked)"><span class="slider"></span></label>
          </div>
        </div>

        <div class="card">
          <div class="row">
            <div>
              <div class="r-title">Отключить прозрачность и рекламу</div>
              <div class="r-desc">Убирает системный блюр окон и рекламный ID</div>
            </div>
            <label class="switch"><input type="checkbox" id="tw_trans" onchange="toggleTweak('trans', this.checked)"><span class="slider"></span></label>
          </div>
        </div>
      </div>
    </div>

    <div class="page" id="page-net">
      <div class="grid2">
        <div class="card">
          <div class="row">
            <div>
              <div class="r-title">Игровой пинг (TCPNoDelay + Throttling)</div>
              <div class="r-desc">Убирает задержку пакетов и сетевой троттлинг Windows</div>
            </div>
            <label class="switch"><input type="checkbox" id="tw_tcp" onchange="toggleTweak('tcp', this.checked)"><span class="slider"></span></label>
          </div>
        </div>

        <div class="card">
          <div class="row">
            <div>
              <div class="r-title">Очистка кэша DNS</div>
              <div class="r-desc">Сбрасывает устаревшие маршруты (ipconfig /flushdns)</div>
            </div>
            <button class="nbtn" style="width:110px;height:32px;" onclick="runAction('dns')">Сбросить</button>
          </div>
        </div>

        <div class="card">
          <div class="row">
            <div>
              <div class="r-title">Сброс сетевого стека Winsock</div>
              <div class="r-desc">Устраняет скачки пинга и ошибки сетевых сокетов</div>
            </div>
            <button class="nbtn" style="width:110px;height:32px;" onclick="runAction('winsock')">Обновить</button>
          </div>
        </div>
      </div>
    </div>

    <div class="status-bar">
      <span id="status">Готов к работе</span>
      <span style="color:#94A3B8;">proAi Optimizer · v2.1</span>
    </div>
  </div>
</div>

<script>
  function setStatus(msg) { document.getElementById('status').textContent = msg; }

  function openTab(id, title, btn) {
    document.querySelectorAll('.nav-btn').forEach(t => t.classList.remove('active'));
    document.querySelectorAll('.page').forEach(p => p.classList.remove('active'));
    btn.classList.add('active');
    document.getElementById('page-' + id).classList.add('active');
    document.getElementById('p-title').textContent = title;
    if (id === 'clean') scanJunk();
  }

  async function toggleTweak(name, state) {
    setStatus('Применение параметра...');
    setStatus(await pywebview.api.set_tweak(name, state));
  }

  async function runAction(act) {
    setStatus('Выполнение команды...');
    const res = await pywebview.api.run_action(act);
    setStatus(res);
    if (act === 'reset_all' || act === 'boost_all') loadStates();
  }

  async function scanJunk() {
    setStatus('Сканирование временных файлов...');
    const mb = await pywebview.api.scan_junk();
    document.getElementById('junk-size').textContent = mb + ' МБ';
    setStatus('Сканирование завершено');
  }

  async function cleanJunk() {
    setStatus('Очистка системы...');
    const res = await pywebview.api.clean_junk();
    const left = await pywebview.api.scan_junk();
    document.getElementById('junk-size').textContent = left + ' МБ';
    setStatus(res);
  }

  async function loadStates() {
    const st = await pywebview.api.get_states();
    const tag = document.getElementById('adm-tag');
    tag.textContent = st.is_admin ? '✓ ПРАВА АДМИНИСТРАТОРА' : '⚠ ОБЫЧНЫЙ РЕЖИМ';
    for (const [k, v] of Object.entries(st.tweaks)) {
      const el = document.getElementById('tw_' + k);
      if (el) el.checked = v;
    }
  }

  async function updateMetrics() {
    const m = await pywebview.api.get_metrics();
    document.getElementById('m-cpu').textContent = m.cpu + '%';
    document.getElementById('b-cpu').style.width = m.cpu + '%';
    document.getElementById('m-ram').textContent = m.ram + '%';
    document.getElementById('b-ram').style.width = m.ram + '%';
    document.getElementById('m-disk').textContent = m.disk + ' ГБ';
    document.getElementById('b-disk').style.width = m.disk_pct + '%';
  }

  window.addEventListener('pywebviewready', () => {
    loadStates();
    updateMetrics();
    setInterval(updateMetrics, 2000);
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
        cpu = int(psutil.cpu_percent(interval=0.15))
        ram = int(psutil.virtual_memory().percent)
        du = psutil.disk_usage("C:\\")
        disk = round(du.free / (1024 ** 3), 1)
        return {"cpu": cpu, "ram": ram, "disk": disk, "disk_pct": int(du.percent)}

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
        user_temp = os.path.expandvars(r"%LOCALAPPDATA%\Temp")
        dirs = [user_temp, r"C:\Windows\Temp", r"C:\Windows\Prefetch"]
        return [d for d in dirs if d and os.path.exists(d)]

    def scan_junk(self):
        total = 0
        meipass = getattr(sys, "_MEIPASS", "")
        for d in self.get_junk_dirs():
            for root, _, files in os.walk(d):
                if meipass and root.startswith(meipass):
                    continue
                for f in files:
                    try:
                        total += os.path.getsize(os.path.join(root, f))
                    except Exception:
                        pass
        return round(total / (1024 * 1024), 1)

    def clean_junk(self):
        freed = 0
        meipass = getattr(sys, "_MEIPASS", "")
        for d in self.get_junk_dirs():
            for root, dirs, files in os.walk(d, topdown=False):
                if meipass and root.startswith(meipass):
                    continue
                for f in files:
                    fp = os.path.join(root, f)
                    try:
                        sz = os.path.getsize(fp)
                        os.unlink(fp)
                        freed += sz
                    except Exception:
                        pass
                for sub in dirs:
                    sp = os.path.join(root, sub)
                    if meipass and sp.startswith(meipass):
                        continue
                    try:
                        os.rmdir(sp)
                    except Exception:
                        pass
        return f"Очистка завершена! Освобождено {round(freed / (1024 * 1024), 1)} МБ"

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
            width=920, height=640, resizable=False, frameless=True
        )
        api.window = win
        webview.start()
