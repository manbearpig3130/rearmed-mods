"""Song Stems on a GPU, in the settings app (Linux): which GPUs there are, what the helper's gpu/ was set up with, and
the helper's gpu.sh run from Set Up GPU, Download NVIDIA's Copies and Remove (stems/README.md). An NVIDIA GPU is set up
for CUDA; without one, an AMD or Intel GPU for Vulkan, where the helper separates on a card, or on a GPU built into
the processor while the game draws with another.

gpu.sh does the work and says what it does. This runs it in the background and keeps what it says as a terminal would
show it: curl's progress bar writes over its own line. No window here: app.py draws it.
"""
import codecs
import os
import shutil
import signal
import subprocess
import threading

SCRIPT = "gpu.sh"
GPU = "gpu"
NEEDS_DOWNLOAD = 3  # gpu.sh's status when the system's CUDA and cuDNN won't do, and --download may
VULKAN = "Vulkan, with ONNX Runtime's WebGPU plugin"  # what set_up says of a gpu/ set up for Vulkan
MAKERS = {"0x1002": "AMD", "0x8086": "Intel", "0x10de": "NVIDIA"}


def nvidia_gpu(run=subprocess.run):
    """The NVIDIA GPU's name, as its driver's nvidia-smi gives it, or None: no NVIDIA GPU, or no driver for it."""
    try:
        done = run(["nvidia-smi", "--query-gpu=name", "--format=csv,noheader"], stdin=subprocess.DEVNULL,
                   stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=5)
    except (OSError, subprocess.SubprocessError):
        return None
    lines = done.stdout.decode("utf-8", "replace").strip().splitlines() if done.returncode == 0 else []
    return (lines[0].strip() or None) if lines else None


def gpus(drm="/sys/class/drm"):
    """The GPUs the kernel has, each once (by its PCI device, as gpu.sh counts them): their makers ("AMD"), or "GPU"."""
    found = {}
    try:
        cards = sorted(n for n in os.listdir(drm) if n.startswith("card") and n[4:].isdigit())
    except OSError:
        return []
    for card in cards:
        device = os.path.join(drm, card, "device")
        try:
            with open(os.path.join(device, "vendor")) as f:
                vendor = f.read().strip()
        except OSError:
            continue  # (a framebuffer of the firmware's, not a GPU)
        device = os.path.realpath(device)
        if os.path.basename(device).startswith("virtio"):  # (a virtual machine's GPU: its PCI device is the one above)
            device = os.path.dirname(device)
        found.setdefault(device, MAKERS.get(vendor, "GPU"))
    return list(found.values())


def can_set_up(stems):
    """The helper's folder has gpu.sh (a helper from before it hasn't)."""
    return os.path.isfile(os.path.join(stems, SCRIPT))


def set_up(stems):
    """What the helper's gpu/ was set up with ("CUDA 13, with the system's CUDA and cuDNN", or VULKAN), from the
    README.txt gpu.sh leaves in it, or None when there is no gpu/."""
    folder = os.path.join(stems, GPU)
    if not os.path.isdir(folder):
        return None
    try:
        with open(os.path.join(folder, "README.txt"), encoding="utf-8", errors="replace") as f:
            cuda = f.readline().split(":", 1)[0].strip()
    except OSError:
        cuda = ""
    if cuda == "Vulkan":
        return VULKAN
    via = ("NVIDIA's copies of CUDA and cuDNN" if os.path.isdir(os.path.join(folder, "nvidia"))
           else "the system's CUDA and cuDNN")
    return "%s, with %s" % (cuda, via) if cuda.startswith("CUDA") else "With " + via


class Output:
    """What a program prints, as a terminal shows it: after a carriage return, what follows writes over the line."""

    def __init__(self):
        self.lines = [""]
        self._back = False  # a carriage return, with nothing after it yet
        self._decode = codecs.getincrementaldecoder("utf-8")("replace")
        self._lock = threading.Lock()

    def feed(self, data):
        text = self._decode.decode(data)
        with self._lock:
            for ch in text:
                if ch == "\n":
                    self.lines.append("")
                    self._back = False
                elif ch == "\r":
                    self._back = True
                else:
                    if self._back:
                        self.lines[-1] = ""
                        self._back = False
                    self.lines[-1] += ch

    def text(self):
        with self._lock:
            return "\n".join(self.lines).rstrip("\n")


class Run:
    """gpu.sh with ARGS, run in the background: CHANGED() on its thread each time it says more (output.text() has all
    of it), DONE(status) when it has ended. The app keeps one while it runs, and its output after."""

    def __init__(self, stems, args, changed, done, popen=subprocess.Popen):
        self.stems, self.args = stems, list(args)
        self.changed, self.done = changed, done
        self.output = Output()
        self.status = None    # its exit status, once it has ended
        self.stopped = False  # stopped from the app
        # in a session of its own, so that stopping it stops what it runs too (curl, the helper); RS_STEMS_APP: what
        # it says to do next names this app's buttons; COLUMNS: curl's progress bar as wide as the app shows it
        self.proc = popen(["sh", os.path.join(stems, SCRIPT)] + self.args, cwd=stems, stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, start_new_session=True,
                          env=dict(os.environ, RS_STEMS_APP="1", COLUMNS="60"))
        threading.Thread(target=self._read, daemon=True).start()

    @property
    def running(self):
        return self.status is None

    def stop(self):
        """Stops it, with what it runs; what it had half made is taken away when it has ended."""
        if self.status is None and not self.stopped:
            self.stopped = True
            try:
                os.killpg(self.proc.pid, signal.SIGTERM)
            except (ProcessLookupError, PermissionError):
                pass

    def _read(self):
        fd = self.proc.stdout.fileno()
        while True:
            data = os.read(fd, 4096)
            if not data:
                break
            self.output.feed(data)
            self.changed()
        self.proc.stdout.close()
        status = self.proc.wait()
        if self.stopped:
            self._tidy()
        self.status = status
        self.done(status)

    def _tidy(self):
        """What gpu.sh leaves when it is stopped: its gpu.new, or the old gpu/ set aside for the new one."""
        gpu = os.path.join(self.stems, GPU)
        shutil.rmtree(gpu + ".new", ignore_errors=True)
        if os.path.isdir(gpu + ".old"):
            if os.path.isdir(gpu):
                shutil.rmtree(gpu + ".old", ignore_errors=True)
            else:
                os.rename(gpu + ".old", gpu)
