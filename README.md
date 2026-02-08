# 🖥️ Mini OS Kernel Simulator (C++17)

A fully functional **Mini Operating System Kernel Simulator** built using **C++ (OOP + OS concepts)**.  
This project demonstrates **process scheduling, memory management, and a hierarchical file system**, all accessible through a custom shell interface.

---

## 🚀 Features

### 🔹 **1. Process Management (PCB Simulation)**

Each process contains:

- PID
- Name
- Arrival Time
- Burst Time
- Remaining Time
- Priority
- Start / Completion Time
- Waiting & Turnaround Time

### 🔹 **2. CPU Scheduling Algorithms**

Implemented using **polymorphism**:

- **FCFS** (First Come First Serve)
- **SJF** (Shortest Job First, Non-Preemptive)
- **Priority Scheduling (Non-Preemptive)**
- **Round Robin (Preemptive)**

📌 Outputs:

# 🖥️ Mini OS Kernel Simulator (C++17)

A fully functional **Mini Operating System Kernel Simulator** built using **C++ (OOP + OS concepts)**.
This project demonstrates **process scheduling, memory management, and a hierarchical file system**, all accessible through a custom shell interface.

## Features

1. Process Management (PCB Simulation)

   Each process contains: PID, Name, Arrival Time, Burst Time, Remaining Time, Priority, Start/Completion Time and metrics (Waiting & Turnaround).

2. CPU Scheduling Algorithms

   Implemented using polymorphism:
   - FCFS (First Come First Serve)
   - SJF (Shortest Job First, Non-Preemptive)
   - Priority Scheduling (Non-Preemptive)
   - Round Robin (Preemptive)

   Outputs include an ASCII Gantt Chart and per-process + average metrics.

3. Memory Manager
   - First-fit and Best-fit allocation
   - Block splitting and coalescing
   - Fragmentation stats and memory map

4. Simple hierarchical File System

   Commands: `mkdir`, `touch`, `ls`, `cd`, `pwd`, `rm`.

5. Interactive Shell (CLI)

   The program runs an interactive shell with commands such as `addproc`, `listproc`, `runsched`, `memmap`, `alloc`, `dealloc`, `sample`, etc.

## Windows: build & run (PowerShell)

This repository includes a small helper script to build and run the demo on Windows using PowerShell. The script `run_demo.ps1` will:

- Try to compile `minios.cpp` with `g++` (MinGW) if available on PATH.
- If `g++` isn't found, it will try to use `msbuild` if a Visual Studio solution/project exists.
- Run the sample demo (non-interactive) by piping the `sample` then `exit` commands to the executable.

Usage (PowerShell):

```powershell
cd D:\MiniOS\Mini-OS-Kernel-Simulator
.\run_demo.ps1
```

Manual commands (if you prefer):

Compile with g++ (MinGW):

```powershell
g++ -std=c++17 minios.cpp -O2 -o minios.exe
```

Run the interactive shell:

```powershell
.\minios.exe
# then type commands like 'sample', 'help', etc.
```

Run the sample demo non-interactively:

```powershell
Write-Output "sample`nexit`n" | .\minios.exe
```

## Notes

- If you use Visual Studio, open a "Developer Command Prompt for VS" so `msbuild` and the toolchain are on PATH. The helper script will attempt `msbuild` only if a `.sln` or `.vcxproj` is present.
- The repository is cross-platform; the included code comments contain the canonical Linux build command (`g++ -std=c++17 minios.cpp -o minios`).

If you'd like, I can add an MSVC project file or a small Makefile to make building even easier on Windows.
