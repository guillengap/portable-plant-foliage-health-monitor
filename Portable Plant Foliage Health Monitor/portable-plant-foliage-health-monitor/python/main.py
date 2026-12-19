import csv
import os
from datetime import datetime
from arduino.app_utils import Bridge, App
from arduino.app_bricks.web_ui import WebUI

CSV_FILE = "history_foliage.csv"

# Create CSV file header if it doesnt exist
if not os.path.exists(CSV_FILE):
    with open(CSV_FILE, mode="w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow([
            "timestamp", "610nm_R", "680nm_S", "730nm_T", 
            "760nm_U", "810nm_V", "860nm_W", 
            "NDVI", "NDRE", "Ratio_H2O", "Temp_C", "Diagnosis"
        ])

ui = WebUI()

def record_reading(payload: str):
    """Receives CSV string from sketch.ino, saves it and sends it to WebUI"""
    parts = payload.split(",")
    if len(parts) < 11:
        return

    now = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    row = [now] + parts

    # 1. Save history log in Linux
    with open(CSV_FILE, mode="a", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(row)

    # 2. Send real-time data to the web interface
    data_json = {
        "timestamp": now,
        "bandas": [float(x) for x in parts[0:6]],
        "ndvi": float(parts[6]),
        "ndre": float(parts[7]),
        "h2o": float(parts[8]),
        "temp": float(parts[9]),
        "diagnosis": parts[10]
    }
    ui.send_message("new_sample", data_json)
    print(f"[{now}] NDVI={data_json['ndvi']} | NDRE={data_json['ndre']} -> {data_json['diagnosis']}")

# Registrar la función para que el MCU pueda invocarla
Bridge.provide("record_reading", record_reading)

App.run()
