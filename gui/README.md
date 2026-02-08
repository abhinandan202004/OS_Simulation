# MiniOS GUI — README

This folder contains a small Flask-based web GUI (`app.py`) that controls the `minios.exe` simulator (the C++ program in the project root) using a persistent subprocess. The UI is intentionally minimal and is intended for local development and demos.

Contents

- `app.py` — Flask backend that starts and talks to `minios.exe` (endpoints: `/start`, `/stop`, `/cmd`).
- `templates/index.html` — single-page UI that lets you start/stop the simulator and send raw commands.
- `requirements.txt` — Python dependencies (Flask).

Quick start (Windows PowerShell)

1. Build the simulator if you haven't already:

```powershell
cd D:\MiniOS\Mini-OS-Kernel-Simulator
g++ -std=c++17 minios.cpp -O2 -o minios.exe
```

2. Install Python dependencies (once):

```powershell
python -m pip install -r gui\requirements.txt
```

3. Start the GUI backend (Flask dev server):

```powershell
python gui\app.py
```

4. Open your browser at: `http://127.0.0.1:5000`

Usage (UI)

- Click "Start Simulator" to launch `minios.exe`. The backend starts one persistent simulator subprocess and keeps it running.
- Type a simulator command in the input box and click "Send". The command is sent to the simulator's stdin; stdout is captured and returned to the UI.
- Click "Stop Simulator" to terminate the simulator process.

Supported commands
The GUI sends whatever text you type as a shell command to the simulator. Useful commands implemented by `minios` include (see the program `help` for the full list):

- `help` — show available commands
- `sample` — run the built-in sample demo (schedulers, memory, filesystem)
- `addproc <name> <arrival> <burst> [priority]` — add a process
- `listproc` — list processes (now shows state and I/O info)
- `setio <pid> <at> <dur>` — configure I/O blocking for a process
- `runsched <alg> [quantum] [cs]` — run scheduler (alg = fcfs|sjf|priority|rr). For RR provide quantum. Optional `cs` sets context-switch overhead units.
- `memmap`, `alloc`, `dealloc`, `frag` — memory manager commands
- `mkdir`, `touch`, `ls`, `cd`, `pwd`, `rm` — filesystem commands

Examples

- Run the sample demo (non-interactive):
  - Type `sample` and click Send

- Add a process and run FCFS:
  - `addproc A 0 5 1`
  - `addproc B 1 3 0`
  - `listproc`
  - `runsched fcfs`

- Set I/O for process PID 2 and run RR with quantum=2 and CS=1:
  - `setio 2 1 3`
  - `runsched rr 2 1`

Technical notes and limitations

- The backend detects when a command has finished by waiting for the simulator prompt string `minios> `. If a command produces output but does not return the prompt (long-running or blocking commands), the backend will wait until a timeout occurs. The default waiting timeout is finite to avoid hanging the web request.
- The Flask server uses the development server (not intended for production). This is fine for local demos.
- The GUI sends raw shell commands; it doesn't validate input beyond that. Be careful with commands that may alter files or memory.
- The Flask app resolves `minios.exe` relative to the repository root. Make sure `minios.exe` is present at the project root (same folder that contains `minios.cpp`).

Extending the GUI

- Add structured forms for `addproc` and `runsched` so users don't need to type commands manually.
- Parse `minios` output server-side and return structured JSON to the UI for rendering (e.g., render Gantt charts as SVG/HTML).
- Use WebSockets or Server-Sent Events (SSE) to stream output live for long-running commands.
- Build a richer front-end (React/Vue) if you want a polished app.

Troubleshooting

- If `/start` fails with "file not found", verify `minios.exe` exists at the repository root.
- If the UI shows no output or partial output, try increasing the timeout in `gui/app.py` where `send_command` reads stdout.

Security

- This GUI runs on your local machine and starts a local process. Do not expose the Flask dev server to the network. Do not use this setup on untrusted machines.

Questions or next steps

- I can add dedicated UI controls for adding processes, configure I/O visually, and render Gantt charts in the browser. Tell me which UI features you'd like next and I will implement them.
