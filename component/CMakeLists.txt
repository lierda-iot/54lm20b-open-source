# Included by the selected Zephyr application, after find_package(Zephyr).
add_subdirectory(kernel)
add_subdirectory(driver)
if(CONFIG_OPENSDK_LVGL)
    add_subdirectory(thirdparty/lvgl)
endif()
