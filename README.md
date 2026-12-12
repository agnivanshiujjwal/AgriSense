# AgriSense 🌱
### AI-Based Crop Disease Early Warning System

AgriSense is a project I am developing to help farmers monitor the health of their crops using AI and a robotic rover.

The idea is simple: instead of checking every plant manually, a rover will move through the farm row by row and capture images of plant leaves. These images will be analysed by an AI model running on a Raspberry Pi to identify possible disease symptoms.

The system will also collect environmental data using sensors connected to an ESP32. Based on the collected images and sensor readings, AgriSense will generate a report showing possible crop health issues.

## What I am building

- A rover that can move through farm rows.
- A camera system to capture plant images.
- A MobileNetV3-based model for crop disease classification.
- Raspberry Pi for running the AI model.
- ESP32 for collecting sensor data.
- Environmental monitoring and risk analysis.
- A FastAPI backend and web interface for viewing results.

## How it works

1. The rover moves through the farm and captures leaf images.
2. Images are sent for AI-based analysis.
3. The model checks for disease-related patterns.
4. Environmental sensors collect information about farm conditions.
5. The system uses these results to prepare a crop health report.

## System Architecture

The following diagram shows the planned workflow of AgriSense.

```mermaid
flowchart TD
    A["Farm Rover"] --> B["Camera: Plant Image Collection"]
    B --> C["Raspberry Pi"]
    C --> D["MobileNetV3 AI Model"]
    D --> E["Disease Classification"]

    F["Environmental Sensors"] --> G["ESP32"]
    G --> H["Environmental Data"]

    E --> I["FastAPI Backend"]
    H --> I
    I --> J["Web Dashboard"]
    J --> K["Crop Health Report"]
```

**Note:** The complete rover, Raspberry Pi and sensor integration is under development and testing.

## Technologies used

- Python
- TensorFlow / Keras
- MobileNetV3
- Raspberry Pi
- ESP32
- Arduino
- FastAPI
- HTML, CSS and JavaScript

## Repository Structure

- `ai_and_dataset/` — AI model, backend, frontend and sensor-related code.
- `AgriSense_Environmental_AI/` — Environmental data collection and analysis.

## Current Status

AgriSense is still under development. I have worked on the AI model, environmental analysis, backend and embedded firmware. The complete rover-based farm monitoring system is being developed and tested.

## Dataset

Raw and processed dataset files are not included in this repository because of their size.

## License

See [LICENSE](LICENSE).