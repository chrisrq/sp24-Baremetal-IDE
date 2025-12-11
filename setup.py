import subprocess
import os
import sys
import time
import signal


# --- Configuration ---
ENV_SETUP = "/tools/C/ee290-fa24-2/ee290-env.sh"
TARGET_APP = "app"
# --- End Configuration ---


def run_in_new_terminal(command, cwd, terminal_command="gnome-terminal"):
    """Launches a new terminal window and runs the specified command sequentially."""
    cmd_str = f"cd {cwd} && {command}"
    print(f"\nOpening new terminal for: {cmd_str}")

    try:
        subprocess.run([terminal_command, "--", "bash", "-c", cmd_str])
    except FileNotFoundError:
        print(f"Error: {terminal_command} not found. Please install it or use another terminal emulator.")
        raise


def setup_environment(ide_dir):
    """Sources the environment script and returns the resulting environment."""
    print("Setting up execution environment...")

    # Run the source command and capture environment variables
    proc = subprocess.run(
        f"source {ENV_SETUP} && env",
        shell=True,
        capture_output=True,
        text=True,
        executable="/bin/bash",
        check=True
    )
   
    # Parse output into a dictionary
    env_output = dict(line.split('=', 1) for line in proc.stdout.splitlines() if '=' in line)
   
    # Use the current environment as the base and update it
    full_env = os.environ.copy()
    full_env.update(env_output)
    print("Environment setup complete.")
    return full_env


def step_build_and_compile(ide_dir, env):
    """Cleans, configures, and compiles the application."""
    print("\n## 1. Build and Compile ##")

    # The full command to run in sequence (one terminal)
    build_command = """
    echo 'Cleaning previous build...'
    rm -rf build
    echo 'Configuring the build environment...'
    cmake -S ./ -B ./build/ -D CMAKE_BUILD_TYPE=Debug -D CMAKE_TOOLCHAIN_FILE=./riscv-gcc.cmake -D CHIP=dsp24 -D LINKER=dram
    echo 'Building the target application...'
    cmake --build ./build/ --target {TARGET_APP}
    """

    # Replace target app name in the build command
    build_command = build_command.format(TARGET_APP=TARGET_APP)

    # Run the build command in a new terminal
    run_in_new_terminal(build_command, cwd=ide_dir)


def step_start_openocd(ide_dir, env):
    """Starts OpenOCD server in the background (parallel process)."""
    print("\n## 2. Starting OpenOCD Server (Background) ##")
    openocd_config = os.path.join(ide_dir, "platform", "dsp24", "dsp24.cfg")
    openocd_cmd = f"openocd -f {openocd_config}"

    # Run OpenOCD in a new terminal
    run_in_new_terminal(openocd_cmd, cwd=ide_dir)
    time.sleep(2)  # Give OpenOCD a moment to start up and listen on port 3333


def step_run_gdb_commands(ide_dir, env):
    """Runs GDB commands to connect, load, and run the binary."""
    print("\n## 3. Running GDB Commands ##")
    target_elf = os.path.join(ide_dir, "build", f"{TARGET_APP}.elf")

    # Define the GDB command sequence
    gdb_commands = f"""
    target extended-remote localhost:3333
    monitor reset
    x/8wx 0x80000000
    load
    continue
    """

    # Run GDB in a new terminal
    run_in_new_terminal(f"riscv64-unknown-elf-gdb {target_elf} -ex '{gdb_commands}'", cwd=ide_dir)

    print("GDB execution sequence complete. Program should be running on target.")


def print_serial_instructions():
    """Instructs the user how to connect the serial console."""
    print("\n" + "="*80)
    print("## 4. IMPORTANT: Connect Serial Console (Separate Terminal) ##")
    print("="*80)
    print("The program is now running. You need a separate terminal to see the output.")
    print("\nAction Items:")
    print("* **A.** In a new terminal, find the UART device: `ls /dev/ttyUSB*`")
    print("* **B.** Connect using **screen**. Replace `ttyUSBXXX` with your device:")
    print("    >>> screen /dev/ttyUSBXXX 115200")
    print("---")
    print("The OpenOCD server is still running in the background.")
    print("Press **Ctrl+C** in this terminal to kill the OpenOCD server and clean up.")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print("Usage: python run_dsp24.py <path_to_sp24-Baremetal-IDE_directory>")
        print("Example: python run_dsp24.py /tools/C/your_username_here/sp24-Baremetal-IDE")
        sys.exit(1)

    IDE_DIR = sys.argv[1]

    if not os.path.isdir(IDE_DIR):
        print(f"Error: Directory not found: {IDE_DIR}")
        sys.exit(1)

    try:
        # 2. Start Build and Compile (In New Terminal)
        step_build_and_compile(IDE_DIR, env_vars)

        # 3. Start OpenOCD Server (In New Terminal)
        step_start_openocd(IDE_DIR, env_vars)

        # 4. Run GDB Commands (In New Terminal)
        step_run_gdb_commands(IDE_DIR, env_vars)

        # 5. Instructions and Wait for User Interrupt
        print_serial_instructions()

    except (subprocess.CalledProcessError, FileNotFoundError) as e:
        print(f"\nScript execution failed. Error: {e}")
    except KeyboardInterrupt:
        print("\n\nScript terminated by user.")
    finally:
        print("\nCleanup complete.")
