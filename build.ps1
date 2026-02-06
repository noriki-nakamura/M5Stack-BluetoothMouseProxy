# Arduino CLI Build & Upload Script for M5Stack
param (
    [switch]$Upload,
    [string]$Port = "COM3"
)

$FQBN = "m5stack:esp32:m5stack_core"
$SKETCH = "M5Stack-BluetoothMouse.ino"
$LIB_PATH = "$env:USERPROFILE\Arduino\libraries"

Write-Host ">>> Configuring Arduino CLI for M5Stack..."
# 1. Config can remain as is generally
if (-not (Test-Path "$env:USERPROFILE\.arduino15\arduino-cli.yaml")) {
    arduino-cli config init
}

# 2. Add Board Manager URL
arduino-cli config add board_manager.additional_urls https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/arduino/package_m5stack_index.json
arduino-cli config add board_manager.additional_urls https://dl.espressif.com/dl/package_esp32_index.json

# 3. Update Index
Write-Host ">>> Updating Core Index..."
arduino-cli core update-index

# 4. Install Core
Write-Host ">>> Installing M5Stack Core (Version 2.1.4)..."
arduino-cli core install m5stack:esp32@2.1.4

# 5. Install Registry Libraries

# 5. Install Registry Libraries
Write-Host ">>> Installing Registry Libraries..."

function Install-Lib-If-Missing ($libName) {
    $list = arduino-cli lib list $libName
    if ($list -match $libName) {
        Write-Host "   [Skip] '$libName' is already installed."
    } else {
        Write-Host "   [Install] Installing '$libName'..."
        arduino-cli lib install $libName
    }
}

Install-Lib-If-Missing "M5Stack"
Install-Lib-If-Missing "USB Host Shield Library 2.0"


# 7. Compile
Write-Host ">>> Compiling $SKETCH with local libraries..."
# Add --libraries flag to force using the local patched library
arduino-cli compile --fqbn $FQBN --libraries ".\libraries" .

if ($LASTEXITCODE -eq 0) {
    Write-Host ">>> Compilation Success!"
    
    if ($Upload) {
        Write-Host ">>> Uploading to $Port..."
        arduino-cli upload -p $Port --fqbn $FQBN .
    } else {
        Write-Host ">>> Skipping upload. Use -Upload flag to upload."
    }
} else {
    Write-Host ">>> Compilation Failed!"
    exit 1
}
