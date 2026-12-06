"""Launch the real server, run the real C++ client, always clean up."""

import json
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time


def verify(server, client, manifest, output_name):
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        port = s.getsockname()[1]
    address = f"127.0.0.1:{port}"
    process = subprocess.Popen([server, manifest, address])
    try:
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline:
            if process.poll() is not None:
                raise RuntimeError("server exited before readiness")
            try:
                with socket.create_connection(("127.0.0.1", port), timeout=0.2):
                    break
            except OSError:
                time.sleep(0.05)
        else:
            raise RuntimeError("server readiness timed out")
        log = subprocess.check_output(
            [client, address], stderr=subprocess.STDOUT, text=True, timeout=8
        )
        if f'key: "{output_name}"' not in log:
            raise RuntimeError(f"Expected prediction output {output_name}: {log}")
    finally:
        process.terminate()
        try:
            process.wait(timeout=3)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()


server, client, manifest = sys.argv[1:]
verify(server, client, manifest, "high_rating_probability")

manifest = Path(manifest).resolve()
config = json.loads(manifest.read_text())
for model in config["models"]:
    for key in ("artifact", "schema"):
        model[key] = str((manifest.parent / model[key]).resolve())
    model["output_name"] = "alternate_probability"
with tempfile.TemporaryDirectory() as directory:
    custom_manifest = Path(directory) / "models.json"
    custom_manifest.write_text(json.dumps(config))
    verify(server, client, custom_manifest, "alternate_probability")
