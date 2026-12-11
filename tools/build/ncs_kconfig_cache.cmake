# nrf_security writes these derived strings to the CMake cache without
# Kconfig quotes. On reconfiguration Zephyr mistakes them for CLI overrides.
# Keep valid quoted strings and CLI_CONFIG_* overrides supplied by users.
foreach(symbol IN ITEMS MBEDTLS_CONFIG_FILE TF_PSA_CRYPTO_CONFIG_FILE TF_PSA_CRYPTO_USER_CONFIG_FILE)
    set(key "CONFIG_${symbol}")
    if(DEFINED CACHE{${key}} AND NOT "$CACHE{${key}}" MATCHES "^\".*\"$")
        unset(${key} CACHE)
    endif()
endforeach()
