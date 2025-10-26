import tkinter as tk
from tkinter import scrolledtext
import serial
import threading
import time
from time import sleep

# === Serial Config ===
try:
    ser = serial.Serial('COM21', 9600, timeout=0.5)
    time.sleep(2)
except serial.SerialException:
    print("⚠️ Could not connect to COM21")
    exit()

command_history = []
task_commands = []
uart_response_flag = threading.Event()
loop_task_flag = threading.Event()
loop_button_state = {"active": False}

# Position angles
pos_angles = {
    "Pos1": [92, 74, 92, 92, 106, 71],
    "Pos2": [100, 60, 40, 92, 106, 71],
    "Pos3": [60, 100, 80, 92, 106, 71],
    "Live": [50, 50, 50, 50, 50, 50]
}

def send_command(cmd):
    if ser.is_open:
        uart_response_flag.clear()
        full_cmd = cmd.strip() + "\r\n"
        ser.write(full_cmd.encode())
        terminal.insert(tk.END, f"[PC] {cmd}\n")
        terminal.see(tk.END)
        command_history.append(cmd)
        if len(command_history) > 10:
            command_history.pop(0)

def uart_receive():
    while True:
        if ser.in_waiting > 0:
            try:
                line = ser.readline().decode('utf-8').strip()
                if line:
                    terminal.insert(tk.END, f"[Tiva] {line}\n")
                    terminal.see(tk.END)
                    if "Motor" in line and ":" in line:
                        parts = line.split(":")
                        try:
                            motor_index = int(parts[0].split()[-1])
                            pwm_val = int(parts[1].strip())
                            if 0 <= motor_index < 6:
                                angle = round((pwm_val - 50) * (185.0 / 85.0), 1)
                                pos_angles["Live"][motor_index] = int(angle)
                                terminal.insert(tk.END, f"[Live] Motor {motor_index}: {pwm_val} PWM → {angle}°\n")
                        except:
                            pass
                    uart_response_flag.set()
            except UnicodeDecodeError:
                pass

def send_pick(): send_command("pick")
def send_place(): send_command("place")
def send_reset(): send_command("reset")
def request_status(): send_command("status")

def send_pos(pos_name):
    for i in range(6):
        angle_deg = (pos_angles[pos_name][i] - 50) * (185.0 / 85.0)
        send_command(f"angle set {i} {int(angle_deg)}")
        uart_response_flag.wait(timeout=1.0)
        uart_response_flag.clear()

def send_pos1(): send_pos("Pos1")
def send_pos2(): send_pos("Pos2")
def send_pos3(): send_pos("Pos3")

def repeat_last():
    def repeat_runner():
        last_two = command_history[-2:] if len(command_history) >= 2 else command_history
        for cmd in last_two:
            sleep(2)  # Delay before sending
            send_command(cmd)
            if "reset" not in cmd.lower():
                uart_response_flag.wait(timeout=2.0)
                uart_response_flag.clear()
            sleep(1.0)  # Delay after sending
        terminal.insert(tk.END, "[GUI] Last two commands repeated\n")
        terminal.see(tk.END)

    threading.Thread(target=repeat_runner, daemon=True).start()




def send_custom():
    custom = custom_entry.get()
    if custom:
        send_command(custom)
        custom_entry.delete(0, tk.END)

def add_to_task():
    task = task_entry.get().strip()
    if task:
        task_commands.append(task)
        task_log.insert(tk.END, f"{task}\n")
        task_log.see(tk.END)
        task_entry.delete(0, tk.END)

def execute_task():
    def task_runner():
        for cmd in task_commands:
            if cmd.startswith("pos:"):
                pos_name = cmd[4:]
                if pos_name in pos_angles:
                    send_pos(pos_name)
                    continue
            send_command(cmd)
            uart_response_flag.wait(timeout=5.0)
            uart_response_flag.clear()
            sleep(1)
    threading.Thread(target=task_runner, daemon=True).start()

def toggle_loop_task():
    if loop_button_state["active"]:
        loop_task_flag.clear()
        loop_button.config(text="Loop Task")
        loop_button_state["active"] = False
    else:
        loop_task_flag.set()
        loop_button.config(text="Stop Loop")
        loop_button_state["active"] = True
        threading.Thread(target=loop_task_runner, daemon=True).start()

def loop_task_runner():
    while loop_task_flag.is_set():
        for cmd in task_commands:
            if not loop_task_flag.is_set():
                break
            if cmd.startswith("pos:"):
                pos_name = cmd[4:]
                if pos_name in pos_angles:
                    send_pos(pos_name)
                    continue
            send_command(cmd)
            uart_response_flag.wait(timeout=5.0)
            uart_response_flag.clear()
            sleep(1.5)
        sleep(2)

def open_edit_window():
    edit_win = tk.Toplevel(root)
    edit_win.title("Edit Positions")

    row = 0
    entry_dict = {}

    for pos_name in ["Pos1", "Pos2", "Pos3"]:
        tk.Label(edit_win, text=pos_name).grid(row=row, column=0, padx=5, pady=5)
        entry_dict[pos_name] = []
        for i in range(6):
            val = tk.StringVar(value=str(pos_angles[pos_name][i]))
            e = tk.Entry(edit_win, width=5, textvariable=val)
            e.grid(row=row, column=i+1)
            entry_dict[pos_name].append(val)
        def make_copy_func(target=pos_name):
            return lambda: copy_live_to(target, entry_dict[target])
        tk.Button(edit_win, text="← Copy Live", command=make_copy_func(pos_name)).grid(row=row, column=7)
        row += 1

    def save_changes():
        for pos in entry_dict:
            try:
                pos_angles[pos] = [int(var.get()) for var in entry_dict[pos]]
            except ValueError:
                terminal.insert(tk.END, f"[GUI] Invalid value in {pos}\n")
        terminal.insert(tk.END, "[GUI] Position presets updated\n")

    tk.Button(edit_win, text="Save", command=save_changes).grid(row=row, column=0, pady=10)

def copy_live_to(pos_name, entry_fields):
    for i in range(6):
        pwm = pos_angles["Live"][i]
        entry_fields[i].set(str(pwm))
    terminal.insert(tk.END, f"[GUI] Copied Live to {pos_name}\n")

# === GUI Setup ===
root = tk.Tk()
root.title("Tiva Arm Controller")

terminal = scrolledtext.ScrolledText(root, width=60, height=15, bg="black", fg="lime")
terminal.grid(row=0, column=0, columnspan=4, padx=10, pady=5)

custom_entry = tk.Entry(root, width=40)
custom_entry.grid(row=1, column=0, columnspan=2, padx=5)
tk.Button(root, text="Send", command=send_custom).grid(row=1, column=2)

tk.Button(root, text="Pick", width=10, command=send_pick).grid(row=2, column=0, pady=5)
tk.Button(root, text="Place", width=10, command=send_place).grid(row=2, column=1)
tk.Button(root, text="Reset", width=10, command=send_reset).grid(row=2, column=2)
tk.Button(root, text="Status", width=10, command=request_status).grid(row=2, column=3)

tk.Button(root, text="Pos1", width=10, command=send_pos1).grid(row=3, column=0, pady=5)
tk.Button(root, text="Pos2", width=10, command=send_pos2).grid(row=3, column=1)
tk.Button(root, text="Pos3", width=10, command=send_pos3).grid(row=3, column=2)
tk.Button(root, text="Repeat Last", width=12, command=repeat_last).grid(row=3, column=3)

tk.Label(root, text="Enter Task Command:").grid(row=4, column=0, sticky="w", padx=5)
task_entry = tk.Entry(root, width=40)
task_entry.grid(row=4, column=1, columnspan=2)
tk.Button(root, text="Add to Task", command=add_to_task).grid(row=4, column=3)

tk.Label(root, text="Task Command Log:").grid(row=5, column=0, sticky="w", padx=5)
task_log = scrolledtext.ScrolledText(root, width=60, height=7, bg="light yellow")
task_log.grid(row=6, column=0, columnspan=4, padx=10, pady=5)

tk.Button(root, text="Run Task", width=12, command=execute_task).grid(row=7, column=0, pady=10)
loop_button = tk.Button(root, text="Loop Task", width=12, command=toggle_loop_task)
loop_button.grid(row=7, column=1, pady=10)
tk.Button(root, text="Edit Positions", width=12, command=open_edit_window).grid(row=7, column=2, pady=10)

threading.Thread(target=uart_receive, daemon=True).start()
root.protocol("WM_DELETE_WINDOW", lambda: (ser.close(), root.destroy()))
root.mainloop()
