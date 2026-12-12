# AgriSense AI System

This directory contains the crop disease detection software, sensor integration code, machine-learning scripts, and web interface.

## Project structure

- `api/` - FastAPI backend
- `models/` - Trained machine-learning models
- `sensors/` - Arduino and ESP32 firmware
- `src/` - Dataset processing and training scripts
- `website/` - Web frontend
- `data/` - Dataset files (excluded from Git)

## Run the backend

From this directory:

python -m uvicorn api.main:app --host 127.0.0.1 --port 8000 --reload

## Run the frontend

Open another terminal:

cd website
python -m http.server 5500

Open http://127.0.0.1:5500 in your browser.

## Notes

Install the required Python dependencies before running the project.
Large raw and processed datasets are excluded from this repository.
