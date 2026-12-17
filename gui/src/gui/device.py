import serial


class Device:
    def __init__(self, port: str, baudrate: int) -> None:
        self.port = port
        self.baudrate = baudrate
        self.serial = None

    def connect(self) -> None:
        if self.serial is None:
            self.serial = serial.Serial(self.port, self.baudrate)

    def disconnect(self) -> None:
        if self.serial is not None:
            self.serial.close()
            self.serial = None
