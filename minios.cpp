// minios.cpp
// Mini Operating System Kernel Simulator (OOPS + OS) in C++17
// Features: Process/PCB, multiple scheduling algorithms, memory manager, simple filesystem, shell CLI.
//
// Compile: g++ -std=c++17 minios.cpp -o minios
// Run: ./minios

#include <bits/stdc++.h>
using namespace std;

/* ============================
   Utilities
   ============================ */
static int GLOBAL_PID = 1;

string repeat(char c, int n)
{
    return string(max(0, n), c);
}

/* ============================
   Process & PCB
   ============================ */

enum class ProcessState
{
    NEW,
    READY,
    RUNNING,
    WAITING,
    TERMINATED
};

struct Process
{
    int pid;
    string name;
    int arrival_time;
    int burst_time;
    int remaining_time; // for preemptive algorithms
    int priority;
    ProcessState state;

    // simulation runtime helpers
    int time_used = 0;         // CPU time consumed so far
    int io_block_at = -1;      // if >=0, the CPU-time after which process will block for I/O
    int io_block_duration = 0; // duration of the I/O blocking
    int wake_time = -1;        // time when waiting process will become READY

    // For metrics after scheduling
    int start_time = -1;
    int completion_time = -1;
    int waiting_time = 0;
    int turnaround_time = 0;

    Process(string name_, int arrival_, int burst_, int priority_ = 0)
        : pid(GLOBAL_PID++), name(name_), arrival_time(arrival_), burst_time(burst_),
          remaining_time(burst_), priority(priority_), state(ProcessState::NEW) {}

    // Resets runtime-only values so the same process list can be re-run with another scheduler
    void reset_runtime()
    {
        remaining_time = burst_time;
        state = ProcessState::NEW;
        time_used = 0;
        io_block_at = -1;
        io_block_duration = 0;
        wake_time = -1;
        start_time = -1;
        completion_time = -1;
        waiting_time = 0;
        turnaround_time = 0;
    }
};

/* ============================
   Scheduler (OOP polymorphism)
   ============================ */

class Scheduler
{
public:
    virtual ~Scheduler() {}
    // Accepts vector of processes by value (copy) so scheduling does not mutate user's originals
    virtual void schedule(vector<Process> procs) = 0;

public:
    // Print results: Gantt chart and metrics
    void print_metrics_and_gantt(const vector<pair<int, int>> &gantt, const vector<Process> &procs)
    {
        // Gantt chart: gantt is list of (pid, duration) segments in chronological order
        cout << "\n===== GANTT CHART =====\n";
        // Top bar
        cout << " ";
        for (auto &seg : gantt)
        {
            int pid = seg.first;
            int dur = seg.second;
            cout << "+" << repeat('-', max(1, dur * 2));
        }
        cout << "+\n";

        // Middle with PIDs
        cout << " ";
        for (auto &seg : gantt)
        {
            int pid = seg.first;
            int dur = seg.second;
            string label;
            if (pid == 0)
                label = "IDLE";
            else if (pid == -1)
                label = "CS"; // context switch
            else
                label = "P" + to_string(pid);
            int width = max(1, dur * 2);
            int padLeft = (width - (int)label.size()) / 2;
            int padRight = width - (int)label.size() - padLeft;
            cout << "|"
                 << repeat(' ', padLeft)
                 << label
                 << repeat(' ', padRight);
        }
        cout << "|\n";

        // Bottom bar
        cout << " ";
        for (auto &seg : gantt)
        {
            int dur = seg.second;
            cout << "+" << repeat('-', max(1, dur * 2));
        }
        cout << "+\n";

        // Time line
        int time = 0;
        cout << time;
        for (auto &seg : gantt)
        {
            time += seg.second;
            cout << repeat(' ', max(1, seg.second * 2 - (int)to_string(time).size() + 1)) << time;
        }
        cout << "\n\n";

        // Metrics
        cout << "PID\tName\tArrival\tBurst\tStart\tCompletion\tWaiting\tTurnaround\n";
        double total_wait = 0, total_tat = 0;
        for (auto &p : procs)
        {
            cout << p.pid << "\t" << p.name << "\t" << p.arrival_time << "\t" << p.burst_time << "\t";
            cout << (p.start_time == -1 ? -1 : p.start_time) << "\t";
            cout << (p.completion_time == -1 ? -1 : p.completion_time) << "\t\t";
            cout << p.waiting_time << "\t" << p.turnaround_time << "\n";
            total_wait += p.waiting_time;
            total_tat += p.turnaround_time;
        }
        cout << fixed << setprecision(2);
        cout << "\nAverage waiting time: " << (total_wait / procs.size()) << "\n";
        cout << "Average turnaround time: " << (total_tat / procs.size()) << "\n";
        cout << "========================\n\n";
    }
};

/* ----------------------------
   FCFS Scheduler
   ---------------------------- */
class FCFS_Scheduler : public Scheduler
{
public:
    void schedule(vector<Process> procs) override
    {
        // sort by arrival time, then pid
        sort(procs.begin(), procs.end(), [](const Process &a, const Process &b)
             {
            if (a.arrival_time != b.arrival_time) return a.arrival_time < b.arrival_time;
            return a.pid < b.pid; });

        int current_time = 0;
        vector<pair<int, int>> gantt; // (pid, duration)
        for (auto &p : procs)
        {
            if (current_time < p.arrival_time)
            {
                // idle time block
                gantt.emplace_back(0, p.arrival_time - current_time); // pid 0 reserved for idle
                current_time = p.arrival_time;
            }
            p.start_time = current_time;
            p.waiting_time = p.start_time - p.arrival_time;
            current_time += p.burst_time;
            p.completion_time = current_time;
            p.turnaround_time = p.completion_time - p.arrival_time;
            gantt.emplace_back(p.pid, p.burst_time);
        }

        print_metrics_and_gantt(gantt, procs);
    }
};

/* ----------------------------
   SJF (Non-preemptive)
   ---------------------------- */
class SJF_Scheduler : public Scheduler
{
public:
    void schedule(vector<Process> procs) override
    {
        // will pick shortest job from ready queue when CPU free
        int n = procs.size();
        for (auto &p : procs)
            p.reset_runtime();

        // sort by arrival
        sort(procs.begin(), procs.end(), [](const Process &a, const Process &b)
             {
            if (a.arrival_time != b.arrival_time) return a.arrival_time < b.arrival_time;
            return a.burst_time < b.burst_time; });

        int completed = 0;
        int current_time = 0;
        vector<pair<int, int>> gantt;
        vector<bool> done(n, false);

        while (completed < n)
        {
            // find candidates arrived and not done
            int idx = -1;
            int best_burst = INT_MAX;
            for (int i = 0; i < n; ++i)
            {
                if (!done[i] && procs[i].arrival_time <= current_time)
                {
                    if (procs[i].burst_time < best_burst)
                    {
                        best_burst = procs[i].burst_time;
                        idx = i;
                    }
                }
            }
            if (idx == -1)
            {
                // idle to next arrival
                int nextArrival = INT_MAX;
                for (int i = 0; i < n; ++i)
                    if (!done[i])
                        nextArrival = min(nextArrival, procs[i].arrival_time);
                gantt.emplace_back(0, nextArrival - current_time);
                current_time = nextArrival;
                continue;
            }
            auto &p = procs[idx];
            p.start_time = current_time;
            p.waiting_time = p.start_time - p.arrival_time;
            current_time += p.burst_time;
            p.completion_time = current_time;
            p.turnaround_time = p.completion_time - p.arrival_time;
            done[idx] = true;
            completed++;
            gantt.emplace_back(p.pid, p.burst_time);
        }

        print_metrics_and_gantt(gantt, procs);
    }
};

/* ----------------------------
   Priority (Non-preemptive)
   ---------------------------- */
class Priority_Scheduler : public Scheduler
{
public:
    void schedule(vector<Process> procs) override
    {
        // lower priority number => higher priority (like 0 highest)
        int n = procs.size();
        for (auto &p : procs)
            p.reset_runtime();

        int completed = 0;
        int current_time = 0;
        vector<pair<int, int>> gantt;
        vector<bool> done(n, false);

        while (completed < n)
        {
            int idx = -1;
            int best_pr = INT_MAX;
            for (int i = 0; i < n; ++i)
            {
                if (!done[i] && procs[i].arrival_time <= current_time)
                {
                    if (procs[i].priority < best_pr)
                    {
                        best_pr = procs[i].priority;
                        idx = i;
                    }
                    else if (procs[i].priority == best_pr)
                    {
                        if (procs[i].arrival_time < procs[idx].arrival_time)
                            idx = i;
                    }
                }
            }
            if (idx == -1)
            {
                int nextArrival = INT_MAX;
                for (int i = 0; i < n; ++i)
                    if (!done[i])
                        nextArrival = min(nextArrival, procs[i].arrival_time);
                gantt.emplace_back(0, nextArrival - current_time);
                current_time = nextArrival;
                continue;
            }
            auto &p = procs[idx];
            p.start_time = current_time;
            p.waiting_time = p.start_time - p.arrival_time;
            current_time += p.burst_time;
            p.completion_time = current_time;
            p.turnaround_time = p.completion_time - p.arrival_time;
            done[idx] = true;
            completed++;
            gantt.emplace_back(p.pid, p.burst_time);
        }

        print_metrics_and_gantt(gantt, procs);
    }
};

/* ----------------------------
   Round Robin (Preemptive)
   ---------------------------- */
class RR_Scheduler : public Scheduler
{
public:
    RR_Scheduler(int quantum_) : quantum(quantum_) {}
    void schedule(vector<Process> procs) override
    {
        // RR now handled by simulate() in cmd_runsched; keep legacy stub
        cout << "RR_Scheduler: This class is deprecated in favor of the integrated simulator. Use runsched rr <quantum> from the shell which uses the simulator.\n";
    }

private:
    int quantum;
};

/* ============================
   Simulation engine (discrete time)
   - Maintains Ready and Waiting queues
   - Supports context-switch overhead and I/O blocking
   - pick_next is a function that, given the ready deque and the process list, returns the chosen process index (global index)
*/

static void push_gantt_segment(vector<pair<int, int>> &gantt, int pid, int dur)
{
    if (dur <= 0)
        return;
    if (!gantt.empty() && gantt.back().first == pid)
        gantt.back().second += dur;
    else
        gantt.emplace_back(pid, dur);
}

static void simulate(vector<Process> &procs,
                     function<int(const deque<int> &, const vector<Process> &, int)> pick_next,
                     bool preemptive,
                     int quantum,
                     int context_switch_overhead,
                     vector<pair<int, int>> &gantt)
{
    int n = procs.size();
    for (auto &p : procs)
        p.reset_runtime();

    // arrival order indices
    vector<int> arrival_order(n);
    iota(arrival_order.begin(), arrival_order.end(), 0);
    sort(arrival_order.begin(), arrival_order.end(), [&](int a, int b)
         {
        if (procs[a].arrival_time != procs[b].arrival_time) return procs[a].arrival_time < procs[b].arrival_time;
        return procs[a].pid < procs[b].pid; });

    int next_arrival = 0;
    int completed = 0;
    int current_time = 0;
    deque<int> ready;
    vector<pair<int, int>> waiting; // (wake_time, idx)
    vector<bool> terminated(n, false);
    int last_running = -1;
    gantt.clear();

    auto add_new_arrivals = [&]()
    {
        while (next_arrival < n && procs[arrival_order[next_arrival]].arrival_time <= current_time)
        {
            int idx = arrival_order[next_arrival++];
            procs[idx].state = ProcessState::READY;
            ready.push_back(idx);
        }
    };

    add_new_arrivals();

    while (completed < n)
    {
        // wake waiting processes
        for (auto it = waiting.begin(); it != waiting.end();)
        {
            if (it->first <= current_time)
            {
                int idx = it->second;
                procs[idx].state = ProcessState::READY;
                procs[idx].wake_time = -1;
                ready.push_back(idx);
                it = waiting.erase(it);
            }
            else
                ++it;
        }

        add_new_arrivals();

        if (ready.empty())
        {
            // idle until next arrival or next wake event
            int next_event = INT_MAX;
            if (next_arrival < n)
                next_event = min(next_event, procs[arrival_order[next_arrival]].arrival_time);
            for (auto &w : waiting)
                next_event = min(next_event, w.first);
            if (next_event == INT_MAX)
                break;
            int dt = next_event - current_time;
            push_gantt_segment(gantt, 0, dt);
            current_time = next_event;
            continue;
        }

        int chosen = pick_next(ready, procs, current_time);
        // remove chosen from ready deque
        auto it = find(ready.begin(), ready.end(), chosen);
        if (it != ready.end())
            ready.erase(it);

        // context switch overhead if switching between different processes
        if (last_running != -1 && last_running != chosen && context_switch_overhead > 0)
        {
            push_gantt_segment(gantt, -1, context_switch_overhead);
            current_time += context_switch_overhead;
            // waking events or arrivals may occur during CS; process them
            add_new_arrivals();
            for (auto wit = waiting.begin(); wit != waiting.end();)
            {
                if (wit->first <= current_time)
                {
                    int idx = wit->second;
                    procs[idx].state = ProcessState::READY;
                    procs[idx].wake_time = -1;
                    ready.push_back(idx);
                    wit = waiting.erase(wit);
                }
                else
                    ++wit;
            }
        }

        // run the chosen process
        Process &p = procs[chosen];
        if (p.start_time == -1)
            p.start_time = current_time;
        p.state = ProcessState::RUNNING;

        int time_until_io = (p.io_block_at >= 0) ? (p.io_block_at - p.time_used) : INT_MAX;
        int run_budget = preemptive ? quantum : INT_MAX;
        int run_len = min({run_budget, p.remaining_time, time_until_io});
        if (run_len <= 0)
            run_len = 1; // ensure progress

        // execute
        p.remaining_time -= run_len;
        p.time_used += run_len;
        push_gantt_segment(gantt, p.pid, run_len);
        current_time += run_len;

        // check for I/O block
        if (p.io_block_at >= 0 && p.time_used >= p.io_block_at && p.io_block_duration > 0 && p.remaining_time > 0)
        {
            // process blocks for I/O
            p.state = ProcessState::WAITING;
            p.wake_time = current_time + p.io_block_duration;
            waiting.emplace_back(p.wake_time, chosen);
        }
        else if (p.remaining_time == 0)
        {
            p.state = ProcessState::TERMINATED;
            p.completion_time = current_time;
            p.turnaround_time = p.completion_time - p.arrival_time;
            p.waiting_time = p.turnaround_time - p.burst_time;
            terminated[chosen] = true;
            completed++;
        }
        else
        {
            // still has CPU to do
            p.state = ProcessState::READY;
            // requeue if preemptive
            if (preemptive)
                ready.push_back(chosen);
            else
            {
                // In non-preemptive case, it means it ran until IO blocked. If not blocked, it would have completed.
            }
        }

        // set last_running to chosen (for next iteration context switch detection)
        last_running = chosen;
    }

    // finalize any still-running processes (shouldn't be necessary)
    for (int i = 0; i < n; ++i)
    {
        if (!terminated[i] && procs[i].remaining_time == 0)
        {
            procs[i].completion_time = current_time;
            procs[i].turnaround_time = procs[i].completion_time - procs[i].arrival_time;
            procs[i].waiting_time = procs[i].turnaround_time - procs[i].burst_time;
        }
    }
}

/* ============================
   Memory Manager
   ============================ */

struct MemBlock
{
    int id;
    int start;
    int size;
    bool free;
    int pid_allocated; // pid that owns the block, -1 if free

    MemBlock(int id_, int start_, int size_)
        : id(id_), start(start_), size(size_), free(true), pid_allocated(-1) {}
};

class MemoryManager
{
public:
    MemoryManager(int total_size_) : total_size(total_size_)
    {
        blocks.emplace_back(0, 0, total_size);
        next_block_id = 1;
    }

    void reset(int new_total)
    {
        total_size = new_total;
        blocks.clear();
        blocks.emplace_back(0, 0, total_size);
        next_block_id = 1;
    }

    // First-fit allocation
    int allocate_first_fit(int pid, int size)
    {
        for (auto &b : blocks)
        {
            if (b.free && b.size >= size)
            {
                if (b.size == size)
                {
                    b.free = false;
                    b.pid_allocated = pid;
                    print_alloc(pid, b.start, size);
                    return b.id;
                }
                else
                {
                    // split block
                    int oldStart = b.start;
                    int oldSize = b.size;
                    b.size = size;
                    b.free = false;
                    b.pid_allocated = pid;
                    // create new free block after it
                    MemBlock nb(next_block_id++, oldStart + size, oldSize - size);
                    // insert after b
                    auto it = find_if(blocks.begin(), blocks.end(), [&](const MemBlock &mb)
                                      { return mb.id == b.id; });
                    if (it != blocks.end())
                    {
                        blocks.insert(it + 1, nb);
                    }
                    else
                    {
                        blocks.push_back(nb);
                    }
                    print_alloc(pid, oldStart, size);
                    return b.id;
                }
            }
        }
        cout << "Allocation failed: no suitable block found.\n";
        return -1;
    }

    // Best-fit allocation
    int allocate_best_fit(int pid, int size)
    {
        int bestIndex = -1;
        int bestSize = INT_MAX;
        for (int i = 0; i < (int)blocks.size(); ++i)
        {
            if (blocks[i].free && blocks[i].size >= size)
            {
                if (blocks[i].size < bestSize)
                {
                    bestSize = blocks[i].size;
                    bestIndex = i;
                }
            }
        }
        if (bestIndex == -1)
        {
            cout << "Allocation failed: no suitable block found.\n";
            return -1;
        }
        MemBlock &b = blocks[bestIndex];
        if (b.size == size)
        {
            b.free = false;
            b.pid_allocated = pid;
            print_alloc(pid, b.start, size);
            return b.id;
        }
        else
        {
            int oldStart = b.start;
            int oldSize = b.size;
            b.size = size;
            b.free = false;
            b.pid_allocated = pid;
            MemBlock nb(next_block_id++, oldStart + size, oldSize - size);
            blocks.insert(blocks.begin() + bestIndex + 1, nb);
            print_alloc(pid, oldStart, size);
            return b.id;
        }
    }

    bool deallocate_by_pid(int pid)
    {
        bool found = false;
        for (auto &b : blocks)
        {
            if (!b.free && b.pid_allocated == pid)
            {
                b.free = true;
                b.pid_allocated = -1;
                found = true;
            }
        }
        if (!found)
        {
            cout << "No blocks were allocated to PID " << pid << "\n";
            return false;
        }
        coalesce();
        cout << "Deallocated blocks for PID " << pid << "\n";
        return true;
    }

    void print_memory_map()
    {
        cout << "\nMemory Map (start:size) [free/pid]\n";
        for (auto &b : blocks)
        {
            cout << "[" << b.start << ":" << b.size << "] ";
            if (b.free)
                cout << "[FREE]";
            else
                cout << "[PID " << b.pid_allocated << "]";
            cout << "\n";
        }
        cout << "\n";
    }

    void fragmentation_stats()
    {
        int freeBlocks = 0, freeSize = 0;
        for (auto &b : blocks)
        {
            if (b.free)
            {
                freeBlocks++;
                freeSize += b.size;
            }
        }
        cout << "Total memory: " << total_size << ", Free size: " << freeSize << ", Free blocks: " << freeBlocks << "\n";
    }

private:
    int total_size;
    vector<MemBlock> blocks;
    int next_block_id;

    void coalesce()
    {
        // merge adjacent free blocks
        for (int i = 0; i + 1 < (int)blocks.size();)
        {
            if (blocks[i].free && blocks[i + 1].free)
            {
                blocks[i].size += blocks[i + 1].size;
                blocks.erase(blocks.begin() + i + 1);
            }
            else
                ++i;
        }
    }

    void print_alloc(int pid, int start, int size)
    {
        cout << "Allocated PID " << pid << " at [" << start << ":" << size << "]\n";
    }
};

/* ============================
   Simple File System (hierarchical)
   ============================ */

class FSNode
{
public:
    string name;
    bool is_dir;
    FSNode *parent;
    map<string, FSNode *> children; // for directory
    FSNode(string name_, bool dir_, FSNode *parent_)
        : name(name_), is_dir(dir_), parent(parent_) {}

    ~FSNode()
    {
        for (auto &kv : children)
            delete kv.second;
    }
};

class SimpleFileSystem
{
public:
    SimpleFileSystem()
    {
        root = new FSNode("/", true, nullptr);
        cwd = root;
    }
    ~SimpleFileSystem() { delete root; }

    // mkdir path (simple, only relative or single-level)
    bool mkdir(const string &dirName)
    {
        if (!cwd->is_dir)
            return false;
        if (cwd->children.count(dirName))
        {
            cout << "Directory already exists: " << dirName << "\n";
            return false;
        }
        FSNode *node = new FSNode(dirName, true, cwd);
        cwd->children[dirName] = node;
        cout << "Directory created: " << dirName << "\n";
        return true;
    }

    bool touch(const string &fileName)
    {
        if (!cwd->is_dir)
            return false;
        if (cwd->children.count(fileName))
        {
            cout << "File/dir already exists: " << fileName << "\n";
            return false;
        }
        FSNode *node = new FSNode(fileName, false, cwd);
        cwd->children[fileName] = node;
        cout << "File created: " << fileName << "\n";
        return true;
    }

    bool ls()
    {
        if (!cwd->is_dir)
            return false;
        for (auto &kv : cwd->children)
        {
            if (kv.second->is_dir)
                cout << kv.first << "/\t";
            else
                cout << kv.first << "\t";
        }
        cout << "\n";
        return true;
    }

    bool rm(const string &name)
    {
        if (!cwd->is_dir)
            return false;
        auto it = cwd->children.find(name);
        if (it == cwd->children.end())
        {
            cout << "No such file/dir: " << name << "\n";
            return false;
        }
        delete it->second;
        cwd->children.erase(it);
        cout << "Removed: " << name << "\n";
        return true;
    }

    bool cd(const string &name)
    {
        if (name == "/")
        {
            cwd = root;
            return true;
        }
        if (name == "..")
        {
            if (cwd->parent)
                cwd = cwd->parent;
            return true;
        }
        auto it = cwd->children.find(name);
        if (it == cwd->children.end() || !it->second->is_dir)
        {
            cout << "No such directory: " << name << "\n";
            return false;
        }
        cwd = it->second;
        return true;
    }

    void pwd()
    {
        vector<string> parts;
        FSNode *cur = cwd;
        while (cur && cur != root)
        {
            parts.push_back(cur->name);
            cur = cur->parent;
        }
        cout << "/";
        for (int i = (int)parts.size() - 1; i >= 0; --i)
        {
            cout << parts[i] << (i == 0 ? "" : "/");
        }
        cout << "\n";
    }

private:
    FSNode *root;
    FSNode *cwd;
};

/* ============================
   Shell CLI & Integration
   ============================ */

class MiniOSKernelSimulator
{
public:
    MiniOSKernelSimulator() : memmgr(1000)
    { // default memory 1000 units
      // create default scheduler objects (we will instantiate when needed)
    }

    void run_shell()
    {
        cout << "=== Mini OS Kernel Simulator (C++) ===\n";
        print_help();
        string cmd;
        while (true)
        {
            cout << "\nminios> ";
            cout.flush();
            if (!getline(cin, cmd))
                break;
            if (cmd.empty())
                continue;
            vector<string> toks = split(cmd);
            if (toks.empty())
                continue;

            string op = toks[0];

            if (op == "help")
                print_help();
            else if (op == "exit")
            {
                cout << "Exiting...\n";
                break;
            }
            else if (op == "addproc")
                cmd_addproc(toks);
            else if (op == "listproc")
                cmd_listproc();
            else if (op == "runsched")
                cmd_runsched(toks);
            else if (op == "resetproc")
                cmd_resetproc();
            else if (op == "memmap")
                memmgr.print_memory_map();
            else if (op == "alloc")
                cmd_alloc(toks);
            else if (op == "dealloc")
                cmd_dealloc(toks);
            else if (op == "frag")
                memmgr.fragmentation_stats();
            else if (op == "mkdir")
                fs.mkdir(arg_or_empty(toks, 1));
            else if (op == "touch")
                fs.touch(arg_or_empty(toks, 1));
            else if (op == "ls")
                fs.ls();
            else if (op == "rm")
                fs.rm(arg_or_empty(toks, 1));
            else if (op == "cd")
                fs.cd(arg_or_empty(toks, 1));
            else if (op == "pwd")
                fs.pwd();
            else if (op == "clear")
                clear_screen();
            else if (op == "sample")
                cmd_sample();
            else if (op == "setio")
                cmd_setio(toks);
            else
            {
                cout << "Unknown command. Type 'help' to see commands.\n";
            }
        }
    }

private:
    vector<Process> processes;
    MemoryManager memmgr;
    SimpleFileSystem fs;

    // Helpers
    static vector<string> split(const string &s)
    {
        vector<string> out;
        string cur;
        stringstream ss(s);
        while (ss >> cur)
            out.push_back(cur);
        return out;
    }
    static string arg_or_empty(const vector<string> &toks, int idx)
    {
        if ((int)toks.size() > idx)
            return toks[idx];
        return "";
    }

    void print_help()
    {
        cout << "Commands:\n";
        cout << "  help                 : Show this help\n";
        cout << "  addproc <name> <arrival> <burst> [priority]  : Add a process\n";
        cout << "  listproc             : List all processes\n";
        cout << "  resetproc            : Reset runtime values (to rerun scheduling)\n";
        cout << "  runsched <alg> [quantum] : Run scheduler. alg=fcfs|sjf|priority|rr\n";
        cout << "                         For rr, provide quantum (int).\n";
        cout << "  memmap               : Show memory map\n";
        cout << "  alloc <pid> <size> <policy> : Allocate memory for pid. policy=first|best\n";
        cout << "  dealloc <pid>        : Deallocate memory by pid\n";
        cout << "  frag                 : Show fragmentation stats\n";
        cout << "  mkdir <name>         : Create directory in current directory\n";
        cout << "  touch <name>         : Create file in current directory\n";
        cout << "  ls                   : List current directory\n";
        cout << "  rm <name>            : Remove file/directory\n";
        cout << "  cd <name>|/|..       : Change directory\n";
        cout << "  pwd                  : Show current directory path\n";
        cout << "  sample               : Run sample demo (adds processes & runs schedulers)\n";
        cout << "  setio <pid> <at> <dur> : Configure I/O blocking for a process\n";
        cout << "  clear                : Clear screen\n";
        cout << "  exit                 : Exit simulator\n";
    }

    void cmd_addproc(const vector<string> &toks)
    {
        if (toks.size() < 4)
        {
            cout << "Usage: addproc <name> <arrival> <burst> [priority]\n";
            return;
        }
        string name = toks[1];
        int arrival = stoi(toks[2]);
        int burst = stoi(toks[3]);
        int pr = 0;
        if (toks.size() >= 5)
            pr = stoi(toks[4]);
        processes.emplace_back(name, arrival, burst, pr);
        cout << "Process added: PID=" << processes.back().pid << " Name=" << name << " Arrival=" << arrival << " Burst=" << burst << " Priority=" << pr << "\n";
    }

    void cmd_listproc()
    {
        cout << "PID\tName\tArrival\tBurst\tPriority\tState\tIO(at:dur)\n";
        for (auto &p : processes)
        {
            string st;
            switch (p.state)
            {
            case ProcessState::NEW:
                st = "NEW";
                break;
            case ProcessState::READY:
                st = "READY";
                break;
            case ProcessState::RUNNING:
                st = "RUN";
                break;
            case ProcessState::WAITING:
                st = "WAIT";
                break;
            case ProcessState::TERMINATED:
                st = "TERM";
                break;
            }
            cout << p.pid << "\t" << p.name << "\t" << p.arrival_time << "\t" << p.burst_time << "\t" << p.priority << "\t" << st << "\t";
            if (p.io_block_at >= 0)
                cout << "@" << p.io_block_at << ":" << p.io_block_duration;
            else
                cout << "-";
            cout << "\n";
        }
    }

    void cmd_resetproc()
    {
        for (auto &p : processes)
            p.reset_runtime();
        cout << "Process runtime values reset.\n";
    }

    void cmd_runsched(const vector<string> &toks)
    {
        if (toks.size() < 2)
        {
            cout << "Usage: runsched <alg> [quantum] [cs] [--json]\n";
            return;
        }

        // detect JSON flag anywhere and create a working token list
        vector<string> toks2 = toks;
        bool want_json = false;
        for (auto it = toks2.begin(); it != toks2.end();)
        {
            if (*it == "--json" || *it == "json" || *it == "-j")
            {
                want_json = true;
                it = toks2.erase(it);
            }
            else
                ++it;
        }

        string alg = toks2[1];
        // debug: print tokens and json flag (temporary)
        // cout << "[DEBUG_RUNSCHED] toks:";
        // for (auto &t : toks2) cout << t << ",";
        // cout << " want_json=" << want_json << "\n";
        if (processes.empty())
        {
            cout << "No processes. Add processes with addproc.\n";
            return;
        }

        // copy processes so scheduler simulation doesn't mutate user's originals
        vector<Process> procs_copy = processes;

        // default parameters
        bool preemptive = false;
        int quantum = 0;
        int cs_overhead = 1; // context switch overhead in time units (default 1)

        if (alg == "fcfs")
        {
            preemptive = false;
        }
        else if (alg == "sjf")
        {
            preemptive = false;
        }
        else if (alg == "priority")
        {
            preemptive = false;
        }
        else if (alg == "rr")
        {
            if (toks2.size() < 3)
            {
                cout << "Please provide quantum: runsched rr <quantum>\n";
                return;
            }
            quantum = stoi(toks2[2]);
            preemptive = true;
        }
        else
        {
            cout << "Unknown scheduler algorithm: " << alg << "\n";
            return;
        }

        // optional context-switch overhead argument: runsched <alg> [quantum] [cs]
        if ((int)toks2.size() >= 4)
        {
            cs_overhead = stoi(toks2.back());
        }

        cout << "Running scheduler (simulator): " << alg << " (cs=" << cs_overhead << ")...\n";

        // prepare pick_next lambdas
        function<int(const deque<int> &, const vector<Process> &, int)> pick;
        if (alg == "fcfs")
        {
            pick = [](const deque<int> &ready, const vector<Process> &, int)
            { return ready.front(); };
        }
        else if (alg == "sjf")
        {
            pick = [](const deque<int> &ready, const vector<Process> &procs, int)
            {
                int best = -1, best_rem = INT_MAX;
                for (int idx : ready)
                    if (procs[idx].remaining_time < best_rem)
                    {
                        best_rem = procs[idx].remaining_time;
                        best = idx;
                    }
                return best;
            };
        }
        else if (alg == "priority")
        {
            pick = [](const deque<int> &ready, const vector<Process> &procs, int)
            {
                int best = -1, best_pr = INT_MAX;
                for (int idx : ready)
                    if (procs[idx].priority < best_pr)
                    {
                        best_pr = procs[idx].priority;
                        best = idx;
                    }
                return best;
            };
        }
        else
        { // rr
            pick = [](const deque<int> &ready, const vector<Process> &, int)
            { return ready.front(); };
        }

        vector<pair<int, int>> gantt;
        simulate(procs_copy, pick, preemptive, (quantum > 0 ? quantum : 1), cs_overhead, gantt);

        if (want_json)
        {
            // produce structured JSON output
            cout << "{";
            // gantt
            cout << "\"gantt\":";
            cout << "[";
            for (size_t i = 0; i < gantt.size(); ++i)
            {
                cout << "{";
                cout << "\"pid\":" << gantt[i].first << ",";
                cout << "\"dur\":" << gantt[i].second;
                cout << "}";
                if (i + 1 < gantt.size())
                    cout << ",";
            }
            cout << "],";

            // processes
            cout << "\"processes\":";
            cout << "[";
            for (size_t i = 0; i < procs_copy.size(); ++i)
            {
                auto &p = procs_copy[i];
                cout << "{";
                cout << "\"pid\":" << p.pid << ",";
                string nm = p.name;
                for (char &c : nm)
                    if (c == '"' || c == '\\')
                        c = '?';
                cout << "\"name\":\"" << nm << "\",";
                cout << "\"arrival\":" << p.arrival_time << ",";
                cout << "\"burst\":" << p.burst_time << ",";
                cout << "\"start\":" << p.start_time << ",";
                cout << "\"completion\":" << p.completion_time << ",";
                cout << "\"waiting\":" << p.waiting_time << ",";
                cout << "\"turnaround\":" << p.turnaround_time;
                cout << "}";
                if (i + 1 < procs_copy.size())
                    cout << ",";
            }
            cout << "],";

            // averages
            double total_wait = 0, total_tat = 0;
            for (auto &p : procs_copy)
            {
                total_wait += p.waiting_time;
                total_tat += p.turnaround_time;
            }
            cout << "\"avg_wait\":" << fixed << setprecision(2) << (total_wait / procs_copy.size()) << ",";
            cout << "\"avg_turnaround\":" << fixed << setprecision(2) << (total_tat / procs_copy.size());

            cout << "}" << endl;
        }
        else
        {
            // print results using a temporary scheduler object
            FCFS_Scheduler helper; // use any scheduler to access print helper
            helper.print_metrics_and_gantt(gantt, procs_copy);
        }
    }

    void cmd_alloc(const vector<string> &toks)
    {
        if (toks.size() < 4)
        {
            cout << "Usage: alloc <pid> <size> <policy>\n";
            return;
        }
        int pid = stoi(toks[1]);
        int size = stoi(toks[2]);
        string policy = toks[3];
        if (policy == "first")
            memmgr.allocate_first_fit(pid, size);
        else if (policy == "best")
            memmgr.allocate_best_fit(pid, size);
        else
            cout << "Unknown policy. Use first or best.\n";
    }

    void cmd_dealloc(const vector<string> &toks)
    {
        if (toks.size() < 2)
        {
            cout << "Usage: dealloc <pid>\n";
            return;
        }
        int pid = stoi(toks[1]);
        memmgr.deallocate_by_pid(pid);
    }

    // set I/O blocking parameters for a process
    // Usage: setio <pid> <block_at> <duration>
    void cmd_setio(const vector<string> &toks)
    {
        if (toks.size() < 4)
        {
            cout << "Usage: setio <pid> <block_at> <duration>\n";
            return;
        }
        int pid = stoi(toks[1]);
        int block_at = stoi(toks[2]);
        int dur = stoi(toks[3]);
        for (auto &p : processes)
        {
            if (p.pid == pid)
            {
                p.io_block_at = block_at;
                p.io_block_duration = dur;
                cout << "Set I/O for PID " << pid << " at " << block_at << " for " << dur << " units\n";
                return;
            }
        }
        cout << "No such PID: " << pid << "\n";
    }

    void clear_screen()
    {
#ifdef _WIN32
        system("cls");
#else
        // ANSI escape
        cout << "\x1B[2J\x1B[H";
#endif
    }

    // A short sample demonstration to show expected outputs
    void cmd_sample()
    {
        // Clear any existing processes and memory
        processes.clear();
        GLOBAL_PID = 1;
        memmgr.reset(100);

        // Add sample processes
        processes.emplace_back("A", 0, 4, 2);
        processes.emplace_back("B", 1, 3, 1);
        processes.emplace_back("C", 2, 1, 3);
        processes.emplace_back("D", 3, 2, 2);

        // Demonstrate I/O blocking: PID assignments are deterministic from GLOBAL_PID
        // After adding above processes, their PIDs will be 1..4. Make B (PID 2) block after 1 unit for 2 units.
        for (auto &p : processes)
        {
            if (p.name == "B")
            {
                p.io_block_at = 1;
                p.io_block_duration = 2;
            }
            if (p.name == "D")
            {
                p.io_block_at = 1;
                p.io_block_duration = 1;
            }
        }

        cout << "Added sample processes: A(0,4), B(1,3), C(2,1), D(3,2)\n";

        // Run FCFS (via simulator)
        cout << "\n>>> FCFS:\n";
        cmd_runsched(vector<string>{"runsched", "fcfs"});

        // Run SJF (via simulator)
        cout << "\n>>> SJF (non-preemptive):\n";
        cmd_runsched(vector<string>{"runsched", "sjf"});

        // Run Round Robin with quantum 2 (via simulator)
        cout << "\n>>> Round Robin (quantum=2):\n";
        cmd_runsched(vector<string>{"runsched", "rr", "2"});

        // demonstrate memory
        cout << "\n>>> Memory demo (100 units total):\n";
        memmgr.print_memory_map();
        memmgr.allocate_first_fit(1, 30);
        memmgr.allocate_first_fit(2, 20);
        memmgr.allocate_best_fit(3, 10);
        memmgr.print_memory_map();
        memmgr.deallocate_by_pid(2);
        memmgr.print_memory_map();

        // demo file system
        cout << "\n>>> File system demo:\n";
        fs.ls();
        fs.mkdir("docs");
        fs.touch("readme.txt");
        fs.ls();
        fs.cd("docs");
        fs.pwd();
        fs.touch("notes.txt");
        fs.ls();
        fs.cd("..");
        fs.pwd();
    }
};

/* ============================
   Main
   ============================ */

int main()
{
    ios::sync_with_stdio(false);
    // cin.tie(nullptr);

    MiniOSKernelSimulator sim;
    sim.run_shell();
    return 0;
}
