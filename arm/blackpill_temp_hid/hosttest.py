# pip3 install hid

import hid, struct

with hid.Device(0x0483, 0x5750) as dev:
    print("Connected:", dev.product)

    while True:
        data = dev.read(4)  # Blocks until next 2 Hz report arrives
        if len(data) == 4:
            temp_c = struct.unpack("<f", data)[0]
            print(f"Die Temperature: {temp_c:.2f} °C")
