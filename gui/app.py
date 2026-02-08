import os
import subprocess
import threading
import time
import sys
from flask import Flask, render_template, request, jsonify
import json

app = Flask(__name__, template_folder='templates')

# Path to the simulator executable (assumes built in repository root)
# Resolve minios.exe relative to this script so the app works regardless of cwd
MINIOS_EXE = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', 'minios.exe'))


class MiniOSProcess:
    def __init__(self, exe_path):
        # Start the simulator process with pipes
        self.proc = subprocess.Popen([exe_path], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
        self.lock = threading.Lock()
        # Read initial banner until prompt
        self._drain_until_prompt(timeout=2.0)

    def _readline_timeout(self, timeout=1.0):
        # Blocking read for a single line with timeout
        start = time.time()
        line = ''
        while True:
            ch = self.proc.stdout.read(1)
            if ch == '':
                # EOF
                return None
            line += ch
            if ch == '\n':
                return line
            if time.time() - start > timeout:
                return line

    def _drain_until_prompt(self, timeout=5.0):
        # Read output until we see the 'minios> ' prompt or timeout
        out = ''
        start = time.time()
        while True:
            ch = self.proc.stdout.read(1)
            if ch == '':
                break
            out += ch
            if out.endswith('\nminios> ') or out.endswith('minios> '):
                break
            if time.time() - start > timeout:
                break
        return out

    def send_command(self, cmd, timeout=5.0):
        with self.lock:
            if self.proc.poll() is not None:
                return {'ok': False, 'error': 'Simulator process is not running.'}
            # write command
            try:
                self.proc.stdin.write(cmd + '\n')
                self.proc.stdin.flush()
            except Exception as e:
                return {'ok': False, 'error': str(e)}

            # read until prompt
            out = ''
            start = time.time()
            while True:
                ch = self.proc.stdout.read(1)
                if ch == '':
                    # process ended
                    break
                out += ch
                if out.endswith('\nminios> ') or out.endswith('minios> '):
                    break
                if time.time() - start > timeout:
                    break
            # Trim trailing prompt
            out = out.replace('\r', '')
            out = out.replace('\nminios> ', '')
            out = out.replace('minios> ', '')
            return {'ok': True, 'output': out}

    def is_alive(self):
        return self.proc.poll() is None

    def stop(self):
        try:
            self.send_command('exit', timeout=1.0)
        except Exception:
            pass
        self.proc.terminate()


sim = None


@app.route('/')
def index():
    return render_template('index.html')


@app.route('/start', methods=['POST'])
def start_sim():
    global sim
    if sim and sim.is_alive():
        return jsonify({'ok': True, 'msg': 'Already running'})
    try:
        sim = MiniOSProcess(MINIOS_EXE)
        return jsonify({'ok': True, 'msg': 'Started simulator'})
    except Exception as e:
        return jsonify({'ok': False, 'error': str(e)})


@app.route('/stop', methods=['POST'])
def stop_sim():
    global sim
    if not sim:
        return jsonify({'ok': True, 'msg': 'Not running'})
    sim.stop()
    sim = None
    return jsonify({'ok': True, 'msg': 'Stopped'})


@app.route('/cmd', methods=['POST'])
def cmd():
    global sim
    if not sim or not sim.is_alive():
        return jsonify({'ok': False, 'error': 'Simulator not running. Call /start first.'})
    data = request.json or {}
    cmd = data.get('cmd', '')
    if not cmd:
        return jsonify({'ok': False, 'error': 'No cmd provided'})
    res = sim.send_command(cmd, timeout=5.0)
    return jsonify(res)


@app.route('/api/runsched', methods=['POST'])
def api_runsched():
    """Run scheduler via simulator and return structured JSON result.

    Expected JSON body: { "alg": "fcfs" | "sjf" | "priority" | "rr", "quantum": int (optional), "cs": int (optional) }
    """
    global sim
    if not sim or not sim.is_alive():
        return jsonify({'ok': False, 'error': 'Simulator not running. Call /start first.'}), 400
    data = request.json or {}
    alg = data.get('alg')
    if not alg:
        return jsonify({'ok': False, 'error': 'Missing "alg" parameter'}), 400
    parts = ["runsched", alg]
    if alg == 'rr':
        q = data.get('quantum')
        if q is None:
            return jsonify({'ok': False, 'error': 'RR requires quantum parameter'}), 400
        parts.append(str(int(q)))
    # optional cs
    if 'cs' in data and data.get('cs') is not None:
        parts.append(str(int(data.get('cs'))))
    # request json output
    parts.append('--json')
    cmdstr = ' '.join(parts)
    res = sim.send_command(cmdstr, timeout=10.0)
    if not res.get('ok'):
        return jsonify({'ok': False, 'error': res.get('error','unknown')}), 500
    out = res.get('output','').strip()
    try:
        # simulator may print logging lines before the JSON; find first '{'
        idx = out.find('{')
        if idx != -1:
            json_text = out[idx:]
        else:
            json_text = out
        parsed = json.loads(json_text)
    except Exception as e:
        # return raw output for debugging
        return jsonify({'ok': False, 'error': 'Failed to parse JSON from simulator', 'raw': out, 'exc': str(e)}), 500
    return jsonify({'ok': True, 'result': parsed})


if __name__ == '__main__':
    # When run directly, start the simulator subprocess and launch Flask
    try:
        sim = MiniOSProcess(MINIOS_EXE)
    except Exception as e:
        print('Failed to start simulator:', e)
        sys.exit(1)
    app.run(debug=True)
