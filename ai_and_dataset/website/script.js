
(function () {

    "use strict";


    // ========================================================
    // CONFIGURATION
    // ========================================================

    const API_URL =
        window.AGRISENSE_API_URL ||
        "http://127.0.0.1:8000";

    const REQUEST_TIMEOUT_MS = 20000;

    const SENSOR_POLL_MS = 1000;

    const MAX_FILE_BYTES =
        10 * 1024 * 1024;

    const ALLOWED_TYPES = [
        "image/jpeg",
        "image/png",
        "image/webp"
    ];

    const ALLOWED_EXTENSIONS = [
        ".jpg",
        ".jpeg",
        ".png",
        ".webp"
    ];


    // ========================================================
    // ELEMENT HELPER
    // ========================================================

    function el(id) {
        return document.getElementById(id);
    }


    // ========================================================
    // AI SCANNER ELEMENTS
    // ========================================================

    const uploadBox =
        el("uploadBox");

    const imageInput =
        el("imageInput");

    const browseButton =
        el("browseButton");

    const previewContainer =
        el("previewContainer");

    const previewImage =
        el("previewImage");

    const fileName =
        el("fileName");

    const fileSize =
        el("fileSize");

    const removeButton =
        el("removeButton");

    const analyzeButton =
        el("analyzeButton");

    const loadingContainer =
        el("loadingContainer");

    const errorContainer =
        el("errorContainer");

    const errorMessage =
        el("errorMessage");

    const retryButton =
        el("retryButton");

    const resultContainer =
        el("resultContainer");

    const resultImage =
        el("resultImage");

    const diseaseName =
        el("diseaseName");

    const statusBadge =
        el("statusBadge");

    const confidenceValue =
        el("confidenceValue");

    const confidenceFill =
        el("confidenceFill");

    const confidenceLevel =
        el("confidenceLevel");

    const predictionMessage =
        el("predictionMessage");

    const newAnalysisButton =
        el("newAnalysisButton");


    // ========================================================
    // SENSOR ELEMENTS
    // ========================================================

    const temperatureEl =
        el("temperature");

    const humidityEl =
        el("humidity");

    const soilEl =
        el("soil");

    const soilRawEl =
        el("soilRaw");

    const leafRawEl =
        el("leafRaw");

    const mq2El =
        el("mq2");

    const mq135El =
        el("mq135");

    const rainRawEl =
        el("rainRaw");

    const ds18b20El =
        el("ds18b20");

    const ultrasonic1El =
        el("ultrasonic1");

    const ultrasonic2El =
        el("ultrasonic2");

    const ultrasonic3El =
        el("ultrasonic3");

    const motorStatusEl =
        el("motor-status");

    const sensorStatusEl =
        el("sensor-status");

    const lastUpdateEl =
        el("sensor-last-update");


    // ========================================================
    // NEW CONTROL ELEMENTS
    // ========================================================

    // Speed
    const speedSlider =
        el("speedSlider");

    const speedValueEl =
        el("speedValue");


    // Buzzer
    const buzzerButton =
        el("buzzerButton");

    const buzzerStatusEl =
        el("buzzerStatus");


    // Front light
    const frontLightButton =
        el("frontLightButton");

    const frontLightStatusEl =
        el("frontLightStatus");


    // ========================================================
    // MOTOR BUTTONS
    // ========================================================

    const motorButtons =
        document.querySelectorAll(
            "[data-motor]"
        );


    // ========================================================
    // STATE
    // ========================================================

    let selectedFile = null;

    let objectUrl = null;

    let dragDepth = 0;

    let analyzeController = null;

    let sensorController = null;

    let sensorTimer = null;

    let lastSensorData = null;

    let motorBusy = false;

    let currentSpeed = 100;

    let buzzerState = false;

    let frontLightState = false;


    // ========================================================
    // UTILITY
    // ========================================================

    function safeNumber(value) {

        if (
            value === null ||
            value === undefined ||
            value === ""
        ) {
            return null;
        }

        const number =
            Number(value);

        if (
            !Number.isFinite(number)
        ) {
            return null;
        }

        return number;
    }


    // ========================================================
    // PANEL CONTROL
    // ========================================================

    function showPanel(name) {

        const panels = {

            upload:
                uploadBox,

            preview:
                previewContainer,

            loading:
                loadingContainer,

            error:
                errorContainer,

            result:
                resultContainer
        };


        Object.entries(panels)
            .forEach(
                ([key, node]) => {

                    if (!node) {
                        return;
                    }

                    node.classList.toggle(
                        "hidden",
                        key !== name
                    );

                }
            );
    }


    // ========================================================
    // FILE SIZE
    // ========================================================

    function formatFileSize(bytes) {

        if (bytes < 1024) {
            return `${bytes} B`;
        }

        if (
            bytes <
            1024 * 1024
        ) {

            return `${(
                bytes / 1024
            ).toFixed(1)} KB`;
        }

        return `${(
            bytes /
            (1024 * 1024)
        ).toFixed(1)} MB`;
    }


    // ========================================================
    // OBJECT URL CLEANUP
    // ========================================================

    function revokeObjectUrl() {

        if (!objectUrl) {
            return;
        }

        URL.revokeObjectURL(
            objectUrl
        );

        objectUrl = null;
    }


    // ========================================================
    // IMAGE VALIDATION
    // ========================================================

    function validateFile(file) {

        if (!file) {

            return (
                "No image selected."
            );
        }


        const extension =
            "." +
            (
                file.name
                    .split(".")
                    .pop() ||
                ""
            ).toLowerCase();


        const typeOK =
            ALLOWED_TYPES.includes(
                file.type
            );


        const extensionOK =
            ALLOWED_EXTENSIONS.includes(
                extension
            );


        if (
            !typeOK &&
            !extensionOK
        ) {

            return (
                "Please choose a JPG, PNG, or WEBP image."
            );
        }


        if (
            file.size >
            MAX_FILE_BYTES
        ) {

            return (
                "That image is over 10 MB. Please choose a smaller image."
            );
        }


        if (
            file.size === 0
        ) {

            return (
                "The selected image is empty."
            );
        }


        return null;
    }


    // ========================================================
    // ERROR
    // ========================================================

    function showError(message) {

        if (errorMessage) {

            errorMessage.textContent =
                message;
        }

        showPanel("error");
    }


    // ========================================================
    // HANDLE IMAGE FILE
    // ========================================================

    function handleFile(file) {

        const error =
            validateFile(file);


        if (error) {

            showError(error);

            return;
        }


        selectedFile =
            file;


        if (fileName) {

            fileName.textContent =
                file.name;

            fileName.title =
                file.name;
        }


        if (fileSize) {

            fileSize.textContent =
                formatFileSize(
                    file.size
                );
        }


        revokeObjectUrl();


        objectUrl =
            URL.createObjectURL(
                file
            );


        if (previewImage) {

            previewImage.src =
                objectUrl;

            previewImage.alt =
                `Preview of ${file.name}`;
        }


        showPanel(
            "preview"
        );
    }


    // ========================================================
    // RESET AI DETECTOR
    // ========================================================

    function resetDetector() {

        if (analyzeController) {

            analyzeController.abort();

            analyzeController =
                null;
        }


        selectedFile =
            null;


        if (imageInput) {

            imageInput.value =
                "";
        }


        revokeObjectUrl();


        if (previewImage) {

            previewImage.src =
                "";
        }


        if (resultImage) {

            resultImage.src =
                "";
        }


        if (confidenceFill) {

            confidenceFill.style.width =
                "0%";
        }


        if (diseaseName) {

            diseaseName.textContent =
                "Disease name";
        }


        if (statusBadge) {

            statusBadge.textContent =
                "STATUS";
        }


        if (confidenceValue) {

            confidenceValue.textContent =
                "--%";
        }


        if (confidenceLevel) {

            confidenceLevel.textContent =
                "Awaiting analysis";
        }


        if (predictionMessage) {

            predictionMessage.textContent =
                "";
        }


        showPanel(
            "upload"
        );
    }


    // ========================================================
    // FILE INPUT
    // ========================================================

    if (browseButton) {

        browseButton.addEventListener(
            "click",
            function () {

                if (imageInput) {

                    imageInput.click();
                }

            }
        );
    }


    if (imageInput) {

        imageInput.addEventListener(
            "change",
            function () {

                const file =
                    this.files &&
                    this.files[0];

                if (file) {

                    handleFile(file);
                }

            }
        );
    }


    // ========================================================
    // DRAG & DROP
    // ========================================================

    if (uploadBox) {

        uploadBox.addEventListener(
            "dragenter",
            function (event) {

                event.preventDefault();

                dragDepth++;

                uploadBox.classList.add(
                    "drag-over"
                );

            }
        );


        uploadBox.addEventListener(
            "dragover",
            function (event) {

                event.preventDefault();

            }
        );


        uploadBox.addEventListener(
            "dragleave",
            function (event) {

                event.preventDefault();

                dragDepth--;

                if (
                    dragDepth <= 0
                ) {

                    dragDepth = 0;

                    uploadBox.classList.remove(
                        "drag-over"
                    );
                }

            }
        );


        uploadBox.addEventListener(
            "drop",
            function (event) {

                event.preventDefault();

                dragDepth = 0;

                uploadBox.classList.remove(
                    "drag-over"
                );


                const file =
                    event.dataTransfer &&
                    event.dataTransfer.files &&
                    event.dataTransfer.files[0];


                if (file) {

                    handleFile(file);
                }

            }
        );
    }


    // ========================================================
    // REMOVE IMAGE
    // ========================================================

    if (removeButton) {

        removeButton.addEventListener(
            "click",
            function () {

                resetDetector();

            }
        );
    }


    // ========================================================
    // NEW ANALYSIS
    // ========================================================

    if (newAnalysisButton) {

        newAnalysisButton.addEventListener(
            "click",
            function () {

                resetDetector();

            }
        );
    }


    // ========================================================
    // RETRY
    // ========================================================

    if (retryButton) {

        retryButton.addEventListener(
            "click",
            function () {

                if (selectedFile) {

                    showPanel(
                        "preview"
                    );

                }

                else {

                    showPanel(
                        "upload"
                    );
                }

            }
        );
    }


    // ========================================================
    // AI PREDICTION
    // ========================================================

    async function analyzeImage() {

        if (!selectedFile) {

            showError(
                "Please select an image first."
            );

            return;
        }


        if (analyzeController) {

            analyzeController.abort();
        }


        analyzeController =
            new AbortController();


        showPanel(
            "loading"
        );


        let timeout = null;


        try {

            const formData =
                new FormData();


            formData.append(
                "file",
                selectedFile
            );


            timeout =
                setTimeout(
                    function () {

                        if (analyzeController) {
                            analyzeController.abort();
                        }

                    },
                    REQUEST_TIMEOUT_MS
                );


            const response =
                await fetch(
                    `${API_URL}/predict`,
                    {
                        method:
                            "POST",

                        body:
                            formData,

                        signal:
                            analyzeController.signal
                    }
                );


            if (!response.ok) {

                let message =
                    `Prediction failed with HTTP ${response.status}.`;


                try {

                    const errorData =
                        await response.json();


                    if (
                        errorData &&
                        errorData.detail
                    ) {

                        message =
                            String(
                                errorData.detail
                            );
                    }

                }

                catch (_) {}


                throw new Error(
                    message
                );
            }


            const data =
                await response.json();


            console.log(
                "[AgriSense] Prediction:",
                data
            );


            displayPrediction(
                data
            );

        }


        catch (error) {

            if (
                error &&
                error.name ===
                    "AbortError"
            ) {

                return;
            }


            console.error(
                "[AgriSense] Prediction error:",
                error
            );


            showError(
                error.message ||
                "Unable to analyze the image."
            );

        }


        finally {

            if (timeout) {
                clearTimeout(timeout);
            }

            analyzeController =
                null;
        }
    }


    // ========================================================
    // ANALYZE BUTTON
    // ========================================================

    if (analyzeButton) {

        analyzeButton.addEventListener(
            "click",
            analyzeImage
        );
    }


    // ========================================================
    // DISPLAY PREDICTION
    // ========================================================

    function displayPrediction(data) {

        if (
            resultImage &&
            selectedFile
        ) {

            resultImage.src =
                objectUrl;

            resultImage.alt =
                "Analyzed leaf image";
        }


        const prediction =
            data.prediction ||
            data.disease ||
            data.result ||
            {};


        const name =
            prediction.disease ||
            prediction.name ||
            data.disease ||
            data.predicted_class ||
            "Unknown";


        let confidence =
            prediction.confidence;


        if (
            confidence ===
            undefined
        ) {

            confidence =
                data.confidence;
        }


        confidence =
            safeNumber(
                confidence
            );


        if (
            confidence !== null &&
            confidence <= 1
        ) {

            confidence *=
                100;
        }


        if (confidence === null) {

            confidence = 0;
        }


        confidence =
            Math.max(
                0,
                Math.min(
                    100,
                    confidence
                )
            );


        if (diseaseName) {

            diseaseName.textContent =
                String(name);
        }


        if (confidenceValue) {

            confidenceValue.textContent =
                `${confidence.toFixed(1)}%`;
        }


        if (confidenceFill) {

            confidenceFill.style.width =
                `${confidence}%`;
        }


        if (confidenceLevel) {

            if (confidence >= 85) {

                confidenceLevel.textContent =
                    "High confidence";

            }

            else if (
                confidence >= 60
            ) {

                confidenceLevel.textContent =
                    "Moderate confidence";

            }

            else {

                confidenceLevel.textContent =
                    "Low confidence";
            }
        }


        if (statusBadge) {

            statusBadge.textContent =
                "ANALYZED";
        }


        if (predictionMessage) {

            predictionMessage.textContent =
                data.message ||
                "Analysis completed successfully.";
        }


        showPanel(
            "result"
        );
    }


    // ========================================================
    // SENSOR STATUS
    // ========================================================

    function setSensorStatus(
        online,
        message
    ) {

        if (!sensorStatusEl) {
            return;
        }


        sensorStatusEl.classList.toggle(
            "sensor-online",
            online
        );


        sensorStatusEl.classList.toggle(
            "sensor-offline",
            !online
        );


        sensorStatusEl.textContent =
            online
                ? "● ESP32 ONLINE"
                : `● ${
                    message ||
                    "ESP32 OFFLINE"
                }`;
    }


    // ========================================================
    // TEMPERATURE
    // ========================================================

    function updateTemperature(value) {

        if (!temperatureEl) {
            return;
        }


        const number =
            safeNumber(value);


        if (number === null) {

            temperatureEl.textContent =
                "-- °C";

            return;
        }


        temperatureEl.textContent =
            `${number.toFixed(1)} °C`;
    }


    // ========================================================
    // HUMIDITY
    // ========================================================

    function updateHumidity(value) {

        if (!humidityEl) {
            return;
        }


        const number =
            safeNumber(value);


        if (number === null) {

            humidityEl.textContent =
                "-- %";

            return;
        }


        humidityEl.textContent =
            `${number.toFixed(1)} %`;
    }


    // ========================================================
    // SOIL MOISTURE
    // ========================================================

    function updateSoil(value) {

        if (!soilEl) {
            return;
        }


        const number =
            safeNumber(value);


        if (number === null) {

            soilEl.textContent =
                "-- %";

            return;
        }


        soilEl.textContent =
            `${number.toFixed(0)} %`;
    }


    // ========================================================
    // SOIL RAW
    // ========================================================

    function updateSoilRaw(value) {

        if (!soilRawEl) {
            return;
        }


        const number =
            safeNumber(value);


        soilRawEl.textContent =
            number === null
                ? "--"
                : Math.round(number);
    }


    // ========================================================
    // MQ-2
    // ========================================================

    function updateMQ2(value) {

        if (!mq2El) {
            return;
        }


        const number =
            safeNumber(value);


        mq2El.textContent =
            number === null
                ? "--"
                : Math.round(number);
    }


    // ========================================================
    // MQ-135
    // ========================================================

    function updateMQ135(value) {

        if (!mq135El) {
            return;
        }


        const number =
            safeNumber(value);


        mq135El.textContent =
            number === null
                ? "--"
                : Math.round(number);
    }


    // ========================================================
    // DISTANCE FORMAT
    // ========================================================

    function formatDistance(value) {

        const number =
            safeNumber(value);


        if (
            number === null ||
            number < 0
        ) {

            return "-- cm";
        }


        return `${number.toFixed(1)} cm`;
    }


    // ========================================================
    // UPDATE ALL ESP32 SENSOR UI
    // ========================================================

    function updateSensorUI(sensors) {

        if (
            !sensors ||
            typeof sensors !==
                "object"
        ) {

            console.warn(
                "[AgriSense] Invalid sensor data:",
                sensors
            );

            return;
        }


        updateTemperature(
            sensors.temperature
        );


        updateHumidity(
            sensors.humidity
        );


        updateSoil(
            sensors.soil
        );


        updateSoilRaw(
            sensors.soilRaw
        );


        updateMQ2(
            sensors.mq2
        );


        updateMQ135(
            sensors.mq135
        );


        // Leaf moisture
        const leaf =
            safeNumber(
                sensors.leafRaw
            );


        if (leafRawEl) {

            leafRawEl.textContent =
                leaf === null
                    ? "--"
                    : Math.round(leaf);
        }


        // Rain
        const rain =
            safeNumber(
                sensors.rainRaw
            );


        if (rainRawEl) {

            rainRawEl.textContent =
                rain === null
                    ? "--"
                    : Math.round(rain);
        }


        // DS18B20
        const ds =
            safeNumber(
                sensors.ds18b20
            );


        if (ds18b20El) {

            ds18b20El.textContent =
                ds === null
                    ? "-- °C"
                    : `${ds.toFixed(2)} °C`;
        }


        // Ultrasonic 1
        if (ultrasonic1El) {

            ultrasonic1El.textContent =
                formatDistance(
                    sensors.ultrasonic1
                );
        }


        // Ultrasonic 2
        if (ultrasonic2El) {

            ultrasonic2El.textContent =
                formatDistance(
                    sensors.ultrasonic2
                );
        }


        // Ultrasonic 3
        if (ultrasonic3El) {

            ultrasonic3El.textContent =
                formatDistance(
                    sensors.ultrasonic3
                );
        }


        // Motor
        const motor =
            String(
                sensors.motor ||
                "STOP"
            ).toUpperCase();


        if (motorStatusEl) {

            motorStatusEl.textContent =
                `● ${motor}`;
        }


        // Optional speed from ESP32
        const speed =
            safeNumber(
                sensors.speed
            );


        if (speed !== null) {

            currentSpeed =
                Math.max(
                    0,
                    Math.min(
                        255,
                        Math.round(speed)
                    )
                );

            updateSpeedUI();
        }


        // Optional buzzer state
        if (
            sensors.buzzer !==
            undefined
        ) {

            buzzerState =
                Boolean(
                    sensors.buzzer
                );

            updateBuzzerUI();
        }


        // Optional front light state
        if (
            sensors.frontLight !==
            undefined
        ) {

            frontLightState =
                Boolean(
                    sensors.frontLight
                );

            updateFrontLightUI();
        }


        // Save state
        lastSensorData = {

            temperature:
                safeNumber(
                    sensors.temperature
                ),

            humidity:
                safeNumber(
                    sensors.humidity
                ),

            soil:
                safeNumber(
                    sensors.soil
                ),

            soilRaw:
                safeNumber(
                    sensors.soilRaw
                ),

            leafRaw:
                safeNumber(
                    sensors.leafRaw
                ),

            mq2:
                safeNumber(
                    sensors.mq2
                ),

            mq135:
                safeNumber(
                    sensors.mq135
                ),

            rainRaw:
                safeNumber(
                    sensors.rainRaw
                ),

            ds18b20:
                safeNumber(
                    sensors.ds18b20
                ),

            ultrasonic1:
                safeNumber(
                    sensors.ultrasonic1
                ),

            ultrasonic2:
                safeNumber(
                    sensors.ultrasonic2
                ),

            ultrasonic3:
                safeNumber(
                    sensors.ultrasonic3
                ),

            motor:
                motor,

            speed:
                currentSpeed,

            buzzer:
                buzzerState,

            frontLight:
                frontLightState
        };


        if (lastUpdateEl) {

            lastUpdateEl.textContent =
                "Last update: " +
                new Date()
                    .toLocaleTimeString();
        }
    }


    // ========================================================
    // FETCH ESP32 SENSOR DATA
    // ========================================================

    async function fetchSensorData() {

        if (sensorController) {

            sensorController.abort();
        }


        sensorController =
            new AbortController();


        try {

            const response =
                await fetch(
                    `${API_URL}/sensors`,
                    {
                        method:
                            "GET",

                        cache:
                            "no-store",

                        signal:
                            sensorController
                                .signal,

                        headers: {
                            "Accept":
                                "application/json"
                        }
                    }
                );


            if (!response.ok) {

                throw new Error(
                    `Sensor API returned HTTP ${response.status}`
                );
            }


            const data =
                await response.json();


            console.log(
                "[AgriSense] ESP32 sensors:",
                data
            );


            let sensors;


            if (
                data &&
                data.sensors &&
                typeof data.sensors ===
                    "object"
            ) {

                sensors =
                    data.sensors;

            }

            else {

                sensors =
                    data;
            }


            updateSensorUI(
                sensors
            );


            const status =
                String(
                    data?.status ||
                    "online"
                ).toLowerCase();


            const online =
                status === "online" ||
                status === "connected" ||
                status === "ok" ||
                status === "ready";


            setSensorStatus(
                online,
                online
                    ? null
                    : "ESP32 OFFLINE"
            );
        }


        catch (error) {

            if (
                error &&
                error.name ===
                    "AbortError"
            ) {

                return;
            }


            console.error(
                "[AgriSense] Sensor error:",
                error
            );


            setSensorStatus(
                false,
                "Waiting for ESP32..."
            );


            if (lastUpdateEl) {

                lastUpdateEl.textContent =
                    "Waiting for ESP32 data...";
            }
        }


        finally {

            sensorController =
                null;
        }
    }


    // ========================================================
    // MOTOR COMMAND
    // ========================================================

    async function sendMotorCommand(command) {

        if (motorBusy) {
            return;
        }


        const validCommands = [
            "forward",
            "backward",
            "left",
            "right",
            "stop"
        ];


        if (
            !validCommands.includes(
                command
            )
        ) {

            console.error(
                "[AgriSense] Invalid motor command:",
                command
            );

            return;
        }


        motorBusy = true;


        try {

            const response =
                await fetch(
                    `${API_URL}/motor/${command}`,
                    {
                        method:
                            "POST",

                        cache:
                            "no-store",

                        headers: {
                            "Accept":
                                "application/json"
                        }
                    }
                );


            if (!response.ok) {

                let message =
                    `Motor API returned HTTP ${response.status}.`;


                try {

                    const errorData =
                        await response.json();


                    if (
                        errorData &&
                        errorData.detail
                    ) {

                        message =
                            String(
                                errorData.detail
                            );
                    }

                }

                catch (_) {}


                throw new Error(
                    message
                );
            }


            const data =
                await response.json();


            console.log(
                "[AgriSense] Motor response:",
                data
            );


            const motor =
                String(
                    data.motor ||
                    command
                ).toUpperCase();


            if (motorStatusEl) {

                motorStatusEl.textContent =
                    `● ${motor}`;
            }


            return data;
        }


        catch (error) {

            console.error(
                "[AgriSense] Motor error:",
                error
            );


            if (motorStatusEl) {

                motorStatusEl.textContent =
                    "● ERROR";
            }


            throw error;
        }


        finally {

            motorBusy = false;
        }
    }


    // ========================================================
    // MOTOR BUTTON EVENTS
    // ========================================================

    motorButtons.forEach(
        function (button) {

            button.addEventListener(
                "click",
                function () {

                    const command =
                        button.dataset.motor;


                    sendMotorCommand(
                        command
                    ).catch(
                        function () {}
                    );

                }
            );

        }
    );


    // ========================================================
    // SPEED UI
    // ========================================================

    function updateSpeedUI() {

        if (speedSlider) {

            speedSlider.value =
                currentSpeed;
        }


        if (speedValueEl) {

            speedValueEl.textContent =
                String(currentSpeed);
        }
    }


    // ========================================================
    // SEND SPEED
    // ========================================================

    async function setMotorSpeed(speed) {

        speed =
            safeNumber(speed);


        if (speed === null) {
            return;
        }


        speed =
            Math.max(
                0,
                Math.min(
                    255,
                    Math.round(speed)
                )
            );


        currentSpeed =
            speed;


        updateSpeedUI();


        try {

            // Primary endpoint:
            // POST /motor/speed
            //
            // Body:
            // 0-255

            const response =
                await fetch(
                    `${API_URL}/motor/speed`,
                    {
                        method:
                            "POST",

                        cache:
                            "no-store",

                        headers: {
                            "Content-Type":
                                "text/plain",

                            "Accept":
                                "application/json"
                        },

                        body:
                            String(speed)
                    }
                );


            if (!response.ok) {

                throw new Error(
                    `Speed API returned HTTP ${response.status}`
                );
            }


            const data =
                await response.json();


            console.log(
                "[AgriSense] Speed:",
                data
            );


            if (
                data &&
                data.speed !==
                    undefined
            ) {

                currentSpeed =
                    Math.max(
                        0,
                        Math.min(
                            255,
                            Math.round(
                                Number(
                                    data.speed
                                )
                            )
                        )
                    );

                updateSpeedUI();
            }


            return data;
        }


        catch (error) {

            console.error(
                "[AgriSense] Speed control error:",
                error
            );
        }
    }


    // ========================================================
    // SPEED SLIDER
    // ========================================================

    if (speedSlider) {

        speedSlider.min = "0";

        speedSlider.max = "255";

        speedSlider.step = "1";


        speedSlider.value =
            currentSpeed;


        speedSlider.addEventListener(
            "input",
            function () {

                currentSpeed =
                    Number(
                        this.value
                    );

                updateSpeedUI();

            }
        );


        speedSlider.addEventListener(
            "change",
            function () {

                setMotorSpeed(
                    this.value
                );

            }
        );
    }


    updateSpeedUI();


    // ========================================================
    // BUZZER UI
    // ========================================================

    function updateBuzzerUI() {

        if (buzzerStatusEl) {

            buzzerStatusEl.textContent =
                buzzerState
                    ? "ON"
                    : "OFF";
        }


        if (buzzerButton) {

            buzzerButton.classList.toggle(
                "active",
                buzzerState
            );

            buzzerButton.setAttribute(
                "aria-pressed",
                String(buzzerState)
            );
        }
    }


    // ========================================================
    // BUZZER COMMAND
    // ========================================================

    async function setBuzzer(state) {

        const command =
            state
                ? "on"
                : "off";


        try {

            const response =
                await fetch(
                    `${API_URL}/buzzer/${command}`,
                    {
                        method:
                            "POST",

                        cache:
                            "no-store",

                        headers: {
                            "Accept":
                                "application/json"
                        }
                    }
                );


            if (!response.ok) {

                throw new Error(
                    `Buzzer API returned HTTP ${response.status}`
                );
            }


            const data =
                await response.json();


            buzzerState =
                state;


            updateBuzzerUI();


            console.log(
                "[AgriSense] Buzzer:",
                data
            );


            return data;
        }


        catch (error) {

            console.error(
                "[AgriSense] Buzzer error:",
                error
            );
        }
    }


    // ========================================================
    // BUZZER BUTTON
    // ========================================================

    if (buzzerButton) {

        buzzerButton.addEventListener(
            "click",
            function () {

                setBuzzer(
                    !buzzerState
                );

            }
        );
    }


    updateBuzzerUI();


    // ========================================================
    // FRONT LIGHT UI
    // ========================================================

    function updateFrontLightUI() {

        if (frontLightStatusEl) {

            frontLightStatusEl.textContent =
                frontLightState
                    ? "ON"
                    : "OFF";
        }


        if (frontLightButton) {

            frontLightButton.classList.toggle(
                "active",
                frontLightState
            );

            frontLightButton.setAttribute(
                "aria-pressed",
                String(frontLightState)
            );
        }
    }


    // ========================================================
    // FRONT LIGHT COMMAND
    // ========================================================

    async function setFrontLight(state) {

        const command =
            state
                ? "on"
                : "off";


        try {

            const response =
                await fetch(
                    `${API_URL}/light/${command}`,
                    {
                        method:
                            "POST",

                        cache:
                            "no-store",

                        headers: {
                            "Accept":
                                "application/json"
                        }
                    }
                );


            if (!response.ok) {

                throw new Error(
                    `Front light API returned HTTP ${response.status}`
                );
            }


            const data =
                await response.json();


            frontLightState =
                state;


            updateFrontLightUI();


            console.log(
                "[AgriSense] Front light:",
                data
            );


            return data;
        }


        catch (error) {

            console.error(
                "[AgriSense] Front light error:",
                error
            );
        }
    }


    // ========================================================
    // FRONT LIGHT BUTTON
    // ========================================================

    if (frontLightButton) {

        frontLightButton.addEventListener(
            "click",
            function () {

                setFrontLight(
                    !frontLightState
                );

            }
        );
    }


    updateFrontLightUI();


    // ========================================================
    // KEYBOARD MOTOR CONTROL
    // ========================================================
    //
    // W / ArrowUp    = FORWARD
    // S / ArrowDown  = BACKWARD
    // A / ArrowLeft  = LEFT
    // D / ArrowRight = RIGHT
    // SPACE          = STOP
    //
    // ========================================================

    document.addEventListener(
        "keydown",
        function (event) {

            const tag =
                event.target &&
                event.target.tagName
                    ? event.target.tagName
                        .toLowerCase()
                    : "";


            if (
                tag === "input" ||
                tag === "textarea" ||
                tag === "select"
            ) {

                return;
            }


            let command =
                null;


            switch (
                event.key.toLowerCase()
            ) {

                case "w":
                case "arrowup":

                    command =
                        "forward";

                    break;


                case "s":
                case "arrowdown":

                    command =
                        "backward";

                    break;


                case "a":
                case "arrowleft":

                    command =
                        "left";

                    break;


                case "d":
                case "arrowright":

                    command =
                        "right";

                    break;


                case " ":

                    command =
                        "stop";

                    break;


                default:

                    return;
            }


            event.preventDefault();


            sendMotorCommand(
                command
            ).catch(
                function () {}
            );

        }
    );


    // ========================================================
    // START SENSOR POLLING
    // ========================================================

    function startSensorPolling() {

        if (sensorTimer) {
            return;
        }


        fetchSensorData();


        sensorTimer =
            setInterval(
                fetchSensorData,
                SENSOR_POLL_MS
            );


        console.log(
            "[AgriSense] ESP32 sensor polling started."
        );
    }


    // ========================================================
    // STOP SENSOR POLLING
    // ========================================================

    function stopSensorPolling() {

        if (sensorTimer) {

            clearInterval(
                sensorTimer
            );

            sensorTimer =
                null;
        }


        if (sensorController) {

            sensorController.abort();

            sensorController =
                null;
        }


        console.log(
            "[AgriSense] Sensor polling stopped."
        );
    }


    // ========================================================
    // PAGE VISIBILITY
    // ========================================================

    document.addEventListener(
        "visibilitychange",
        function () {

            if (document.hidden) {

                stopSensorPolling();

            }

            else {

                startSensorPolling();
            }

        }
    );


    // ========================================================
    // CLEANUP
    // ========================================================

    window.addEventListener(
        "beforeunload",
        function () {

            stopSensorPolling();

            revokeObjectUrl();
        }
    );


    // ========================================================
    // GLOBAL DEBUG API
    // ========================================================

    window.AgriSense = {

        getSensors:
            function () {

                return lastSensorData;
            },


        refreshSensors:
            function () {

                return fetchSensorData();
            },


        motor:
            function (command) {

                return sendMotorCommand(
                    command
                );
            },


        speed:
            function (value) {

                return setMotorSpeed(
                    value
                );
            },


        buzzer:
            function (state) {

                return setBuzzer(
                    Boolean(state)
                );
            },


        frontLight:
            function (state) {

                return setFrontLight(
                    Boolean(state)
                );
            },


        getAPI:
            function () {

                return API_URL;
            },


        resetScanner:
            function () {

                resetDetector();
            }

    };


    // ========================================================
    // START APPLICATION
    // ========================================================

    if (temperatureEl) {

        startSensorPolling();
    }


    // ========================================================
    // CONSOLE
    // ========================================================

    console.log(
        "================================================"
    );

    console.log(
        "       AGRISENSE AI FRONTEND READY 🌱"
    );

    console.log(
        "================================================"
    );

    console.log(
        "FastAPI:",
        API_URL
    );

    console.log(
        "Prediction:",
        `${API_URL}/predict`
    );

    console.log(
        "Sensors:",
        `${API_URL}/sensors`
    );

    console.log(
        "Motor:",
        `${API_URL}/motor/*`
    );

    console.log(
        "Speed:",
        `${API_URL}/motor/speed`
    );

    console.log(
        "Buzzer:",
        `${API_URL}/buzzer/*`
    );

    console.log(
        "Front Light:",
        `${API_URL}/light/*`
    );

    console.log(
        "ESP32:",
        "172.28.29.114"
    );

    console.log(
        "Sensor polling:",
        `${SENSOR_POLL_MS} ms`
    );

    console.log(
        "================================================"
    );

})();
