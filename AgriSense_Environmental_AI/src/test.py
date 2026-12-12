
import serial
import time

PORT = "COM34"
BAUD = 115200

try:
    with serial.Serial(PORT, BAUD, timeout=2) as ser:
        print("Connected to ESP32!")
        time.sleep(2)
        ser.reset_input_buffer()

        print("Reading serial data for 20 seconds...\n")

        start = time.time()

        while time.time() - start < 20:
            raw = ser.readline()

            if raw:
                print(repr(raw))

except serial.SerialException as e:
    print("Serial error:", e)
    print("Close Arduino Serial Monitor and retry.")
