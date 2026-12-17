import sys

import serial
import serial.tools.list_ports
from PySide6.QtCore import Qt
from PySide6.QtWidgets import (
    QApplication,
    QComboBox,
    QHBoxLayout,
    QLabel,
    QMainWindow,
    QPushButton,
    QVBoxLayout,
    QWidget,
)

from gui.device import Device

DEBUG = True


class MainWindow(QMainWindow):
    BAUDRATES = (115200,)

    def __init__(self) -> None:
        super().__init__()

        # state that no widget holds
        self.streaming: bool = False
        self.device: Device | None = None

        self.resize(800, 600)
        self.setWindowTitle("PYSensStudio")

        # top: connection
        self.port_dropdown = QComboBox()
        self.port_dropdown.setPlaceholderText("No device detected")
        self.baudrate_dropdown = QComboBox()
        self.baudrate_dropdown.addItems([str(b) for b in self.BAUDRATES])
        self.rescan_button = QPushButton("Rescan")
        self.connect_button = QPushButton("Connect")

        self.rescan_button.clicked.connect(self.scan_ports)
        self.connect_button.clicked.connect(self.toggle_connection)
        self.port_dropdown.activated.connect(self.update_ui)

        top = QHBoxLayout()
        top.addWidget(QLabel("Port:"))
        top.addWidget(self.port_dropdown, 1)
        top.addWidget(QLabel("Baudrate:"))
        top.addWidget(self.baudrate_dropdown)
        top.addWidget(self.rescan_button)
        top.addWidget(self.connect_button)

        middle = QHBoxLayout()

        page = QVBoxLayout()
        page.addLayout(top)
        page.addLayout(middle, 1)

        central = QWidget()
        central.setLayout(page)
        self.setCentralWidget(central)

        self.scan_ports()
        self.set_status("Ready")

    def closeEvent(self, event) -> None:
        self.disconnect_device()
        super().closeEvent(event)

    @property
    def connected(self) -> bool:
        return self.device is not None

    def set_status(self, message: str, timeout: int = 5000) -> None:
        self.statusBar().showMessage(message, timeout)

    def scan_ports(self) -> None:
        self.port_dropdown.clear()
        for port in serial.tools.list_ports.comports():
            if port.manufacturer == "STMicroelectronics":
                self.port_dropdown.addItem(str(port), port.device)
        if self.port_dropdown.count() > 0:
            self.port_dropdown.setCurrentIndex(0)
        self.set_status(f"Found {self.port_dropdown.count()} device(s)")
        self.update_ui()

    def connect_device(self) -> None:
        port = self.port_dropdown.currentData()
        baudrate = int(self.baudrate_dropdown.currentText())
        try:
            device = Device(port, baudrate)
            device.connect()
        except serial.SerialException as e:
            self.set_status(f"Failed: {e}")
            return
        self.device = device
        self.set_status("Connected")

    def disconnect_device(self) -> None:
        if self.device is not None:
            self.device.disconnect()
            self.device = None
            self.set_status("Disconnected")

    def toggle_connection(self) -> None:
        if not self.connected:
            self.connect_device()
        else:
            self.disconnect_device()
        self.update_ui()

    def update_ui(self) -> None:
        self.connect_button.setEnabled(
            self.connected or self.port_dropdown.currentData() is not None
        )
        self.connect_button.setText("Disconnect" if self.connected else "Connect")
        self.port_dropdown.setEnabled(not self.connected)
        self.baudrate_dropdown.setEnabled(not self.connected)
        self.rescan_button.setEnabled(not self.connected)


def main() -> None:
    app = QApplication(sys.argv)
    window = MainWindow()
    if DEBUG:
        window.setAttribute(Qt.WidgetAttribute.WA_ShowWithoutActivating)
        window.move(100, 100)
    window.show()
    sys.exit(app.exec())


if __name__ == "__main__":
    main()
