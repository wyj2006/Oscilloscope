import glob
import os
import shutil
import subprocess
import sys
from argparse import *

vivado_path = None
root = os.path.dirname(__file__)


def find_vivado():
    global vivado_path
    vivado_path = shutil.which("vivado")
    if vivado_path:
        print("自动找到Vivado可执行文件:", vivado_path)
        return


def run_gen_script(script_path, xpr_path):
    modified = []
    for line in open(script_path, encoding="utf-8").readlines():
        if line.startswith("create_project"):
            modified.append(
                f'create_project ${{_xil_proj_name_}} "{os.path.relpath(xpr_path,root).replace('\\','/')}" -part xc7z020clg400-2\n'
            )
        else:
            modified.append(line)
    open(script_path, encoding="utf-8", mode="w").write("".join(modified))

    command = [vivado_path, "-mode", "batch", "-source", script_path]
    print(command)
    subprocess.run(command)


if __name__ == "__main__":
    os.chdir(root)

    parser = ArgumentParser()

    parser.add_argument("--vivado", help="Vivado可执行文件路径")

    parser.add_argument(
        "--main",
        action="store_true",
        help="生成主工程",
    )
    parser.add_argument(
        "--test-display-controller",
        action="store_true",
        help="生成display controller测试工程",
    )
    parser.add_argument(
        "--test-sampler", action="store_true", help="生成sampler测试工程"
    )

    args = parser.parse_args()

    vivado_path = args.vivado
    if vivado_path == None:
        find_vivado()

    gen_all = len(sys.argv) == 1 or len(sys.argv) == 3 and sys.argv[1] == "--vivado"

    if args.main or gen_all:
        run_gen_script(
            os.path.join(root, "gen_project.tcl"),
            os.path.join(root, "..", "build"),
        )
    if args.test_display_controller or gen_all:
        run_gen_script(
            os.path.join(root, "gen_test_display_controller.tcl"),
            os.path.join(root, "..", "build"),
        )
    if args.test_sampler or gen_all:
        run_gen_script(
            os.path.join(root, "gen_test_sampler.tcl"),
            os.path.join(root, "..", "build"),
        )

    for file in glob.glob(os.path.join(root, "vivado*")):
        os.remove(file)
    shutil.rmtree(os.path.join(root, ".Xil"))
