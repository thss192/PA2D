#!/usr/bin/env python3
import os, subprocess, sys
sys.path.insert(0, "/opt/pa2d-web")
src = "/tmp/dbg-check.cpp"
code = "#include <pa2d.h>\nint main(){return 0;}\n"
with open(src, "w") as f:
    f.write(code)
os.chmod(src, 0o644)
print("mode", oct(os.stat(src).st_mode & 0o777), "cwd", os.getcwd())
env = dict(os.environ, HOME="/tmp", EM_CONFIG="/opt/emsdk/.emscripten")
p = subprocess.run(["/usr/bin/setpriv", "--reuid=65534", "--regid=65534", "--clear-groups",
                    "/bin/bash", "/opt/pa2d-web/check_user.sh", src],
                   cwd="/opt/pa2d-web", stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                   timeout=60, env=env)
print("rc", p.returncode)
print(p.stdout.decode("utf-8", "replace")[:800])