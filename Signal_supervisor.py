import serial
import time
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation

# --- CONFIGURATION ---
SERIAL_PORT = 'COM3'  
BAUD_RATE = 115200
MAX_DATA_POINTS = 50   

# Lưu trữ dữ liệu
ir_data = []
pwm_data = []
time_indices = []
counter = 0

# Kết nối Serial
try:
    ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)
    print("Status: Connected to STM32")
except:
    print("Error: Could not connect")
    exit()

# Khởi tạo Figure và 2 đồ thị con
fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(10, 8))

# Đồ thị 1: IR Sensor (Vẫn giữ dạng point-to-point)
line1, = ax1.plot([], [], 'ro-', label='IR Count')
# Đồ thị 2: PWM (CHUYỂN SANG DẠNG POINT-TO-POINT)
line2, = ax2.plot([], [], 'b^-', linewidth=2, label='PWM Duty Cycle (%)')

def init():
    ax1.set_title("IR Sensor Data")
    ax1.grid(True)
    ax2.set_title("PWM Control Signal (Point-to-Point)")
    ax2.set_ylim(-5, 105) # Giữ khung hình PWM cố định 0-100%
    ax2.grid(True)
    return line1, line2

def update(frame):
    global counter
    if ser.in_waiting > 0:
        line = ser.readline().decode('utf-8').strip()
        if "|" in line:
            try:
                # Tách dữ liệu từ chuỗi "San pham/5s: X | PWM Duty: Y%"
                parts = line.split('|')
                ir_val = int(parts[0].split(':')[1].strip())
                pwm_val = int(parts[1].split(':')[1].replace('%', '').strip())

                # Thêm dữ liệu mới
                ir_data.append(ir_val)
                pwm_data.append(pwm_val)
                time_indices.append(counter)
                counter += 1

                # Giới hạn số lượng điểm hiển thị (trượt đồ thị)
                if len(ir_data) > MAX_DATA_POINTS:
                    ir_data.pop(0)
                    pwm_data.pop(0)
                    time_indices.pop(0)

                # Cập nhật tọa độ cho các đường vẽ
                # Đồ thị PWM bây giờ sẽ nối xiên giữa các điểm lấy mẫu
                line1.set_data(range(len(ir_data)), ir_data)
                line2.set_data(range(len(pwm_data)), pwm_data)

                # Tự động điều chỉnh trục X cho cảm giác đồ thị đang trôi
                ax1.relim()
                ax1.autoscale_view()
                ax2.relim()
                ax2.autoscale_view(scaley=False)
                
            except:
                pass
    return line1, line2

ani = FuncAnimation(fig, update, init_func=init, interval=500, blit=False)
plt.tight_layout()
plt.show()
