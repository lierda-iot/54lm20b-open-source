

1. Follow https://docs.zephyrproject.org/latest/develop/getting_started/index.html to setup develop environment.

2. Build and run the blinky demo on an nRF52840dk, to make sure the develop environment is ready.
    cd zephyrproject
    west build -p always -b nrf52840dk_nrf52840 samples\basic\blinky
    west flash

3. Connect your mk8000dk and nRF52840dk as described in uci_host/uci/host/demo/nRF52840-DK/wiring diagram.jpg

4. setup nRF Connect SDK v2.6.1 in a clean path, for example C:\ncs\. This takes signaficant time, and depends on the network environment.
    mkdir v2.6.1
    cd v2.6.1
    west init -m https://github.com/nrfconnect/sdk-nrf --mr v2.6.1
    west update

5. Modify the path("C:\....") to fit your setup in the following cmd to build and run:
    west build -p always -b nrf52840dk_nrf52840 C:\Users\Administrator\uci_host\zephyr_app && west flash


to-do:
    1. add uart w/ handshake, spi_hdx, spi_fdx uci port.

