
import csv
import time
from datetime import datetime
from pathlib import Path

import serial
from serial import SerialException

# AgriSense Environmental AI
PORT = "COM34"
BAUD_RATE = 115200

OUTPUT_FILE = (
    Path(__file__).resolve().parent.parent
    / "data" / "raw" / "environmental_readings.csv"
)

EXPECTED_HEADER = [
    "elapsed_ms", "temp_c", "humidity_pct", "ds18b20_c",
    "soil_raw", "mq2_raw", "mq135_raw",
    "dht_status", "ds18_status"
]

OUTPUT_HEADER = ["timestamp_local"] + EXPECTED_HEADER


def main():
    OUTPUT_FILE.parent.mkdir(parents=True, exist_ok=True)

    file_exists = (
        OUTPUT_FILE.exists()
        and OUTPUT_FILE.stat().st_size > 0
    )

    print(f"Connecting to {PORT} at {BAUD_RATE} baud...")

    try:
        with serial.Serial(
            PORT, BAUD_RATE, timeout=3
        ) as ser:

            # ESP32 may reset when serial opens.
            time.sleep(2)
            ser.reset_input_buffer()

            print("Connected. Waiting for ESP32 CSV header...")

            header_found = False
            rows_saved = 0

            with OUTPUT_FILE.open(
                "a", newline="", encoding="utf-8"
            ) as csv_file:

                writer = csv.writer(csv_file)

                if not file_exists:
                    writer.writerow(OUTPUT_HEADER)
                    csv_file.flush()

                while True:
                    raw_line = ser.readline()

                    if not raw_line:
                        continue

                    line = raw_line.decode(
                        "utf-8", errors="replace"
                    ).strip()

                    if not line:
                        continue

                    try:
                        fields = next(csv.reader([line]))
                    except (csv.Error, StopIteration):
                        print("Skipped malformed serial line.")
                        continue

                    # Wait for the exact firmware CSV header.
                    if fields == EXPECTED_HEADER:
                        if not header_found:
                            header_found = True
                            print("CSV header verified.")
                            print(f"Saving to: {OUTPUT_FILE}")
                            print("Press Ctrl+C to stop.")
                        continue

                    # Ignore boot messages before the CSV header.
                    if not header_found:
                        continue

                    if len(fields) != len(EXPECTED_HEADER):
                        print("Skipped malformed serial record.")
                        continue

                    try:
                        int(fields[0])
                        soil = int(fields[4])
                        mq2 = int(fields[5])
                        mq135 = int(fields[6])

                        # Validate ADC range for 12-bit readings.
                        if not all(
                            0 <= value <= 4095
                            for value in (soil, mq2, mq135)
                        ):
                            raise ValueError("ADC outside expected range")

                        # Temperatures/humidity may be 'nan'
                        # when the DHT sensor fails.
                        for index in (1, 2, 3):
                            value = fields[index].lower()
                            if value != "nan":
                                float(value)

                    except ValueError:
                        print("Skipped invalid numeric record.")
                        continue

                    timestamp = datetime.now().astimezone().isoformat(
                        timespec="seconds"
                    )

                    writer.writerow([timestamp] + fields)
                    csv_file.flush()
                    rows_saved += 1

                    print(
                        f"{timestamp} | "
                        f"Temp={fields[1]} C | "
                        f"Humidity={fields[2]}% | "
                        f"DS18B20={fields[3]} C | "
                        f"Soil={fields[4]} | "
                        f"MQ2={fields[5]} | "
                        f"MQ135={fields[6]} | "
                        f"Saved={rows_saved}"
                    )

    except KeyboardInterrupt:
        print("\nCollection stopped by user.")

    except SerialException as exc:
        print(f"Serial connection error: {exc}")
        print("Close Serial Monitor and check the COM port.")

    print(f"Dataset location: {OUTPUT_FILE}")


if __name__ == "__main__":
    main()
