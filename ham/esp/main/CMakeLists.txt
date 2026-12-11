# Ham's own files, its core from ham/core, the units' frames and signature from NIC-Tiros,
# the boot log's record and line from NIC-SDK.
set(TIROS "${CMAKE_CURRENT_LIST_DIR}/../../../firmware/common")
set(SDK "${CMAKE_CURRENT_LIST_DIR}/../../../../NIC-SDK/bootlog")
set(CORE "${CMAKE_CURRENT_LIST_DIR}/../../core")
set(HAMILTON "${CMAKE_CURRENT_LIST_DIR}/../../../hamilton/drivers")
idf_component_register(
    SRCS "main.c" "radio.c" "store.c" "net.c" "web.c" "ble.c" "usb.c" "${CORE}/ham.c" "${HAMILTON}/sx1262.c" "${TIROS}/frames.c" "${TIROS}/seal.c" "${TIROS}/settings.c" "${TIROS}/pieces.c" "${TIROS}/crc32.c" "${TIROS}/bootnames.c" "${SDK}/bootlog.c" "${TIROS}/listen.c"
    INCLUDE_DIRS "." "${CORE}" "${TIROS}" "${HAMILTON}" "${SDK}"
    EMBED_TXTFILES "../../page/index.html" "../../page/leaflet/leaflet.js" "../../page/leaflet/leaflet.css"
    REQUIRES esp_driver_spi esp_driver_gpio esp_wifi esp_netif esp_event nvs_flash esp_http_server fatfs mbedtls bt esp_timer esp_hw_support)
