import json
import sys
from importlib.resources import files

import serial
import serial.tools.list_ports
from PySide6.QtCore import Qt
from PySide6.QtWidgets import (
    QApplication,
    QComboBox,
    QHBoxLayout,
    QLabel,
    QMainWindow,
    QProgressBar,
    QPushButton,
    QStyle,
    QToolButton,
    QVBoxLayout,
    QWidget,
)
from serial import Serial

import gui
from gui.worker import LoadWorker

DEBUG = True


def dprint(message: str) -> None:
    if DEBUG:
        print(message)


class MainWindow(QMainWindow):
    BAUDRATES = (115200,)
    EXAMPLES_DIR = files(gui) / "examples"
    EXAMPLES = ({"name": "Sensor Fusion 9D", "filename": "sensor_fusion_9d.json"},)

    def __init__(self) -> None:
        super().__init__()

        self.example_loaded: bool = False
        self.streaming: bool = False
        self.device: Serial | None = None
        self.examples: list[str] = ["Sensor Fusion 9D"]
        self.load_worker: LoadWorker | None = None

        self.resize(800, 600)
        self.setWindowTitle("PYSensStudio")

        self.ports_dropdown = QComboBox()
        self.ports_dropdown.setPlaceholderText("No device detected")
        self.baudrates_dropdown = QComboBox()
        self.baudrates_dropdown.addItems([str(b) for b in self.BAUDRATES])
        self.rescan_ports_button = QToolButton()
        self.rescan_ports_button.setIcon(
            self.style().standardIcon(QStyle.StandardPixmap.SP_BrowserReload)
        )
        self.rescan_ports_button.setToolTip("Rescan ports")
        self.connect_button = QPushButton("Connect")

        self.rescan_ports_button.clicked.connect(self.scan_ports)
        self.connect_button.clicked.connect(self.toggle_connection)
        self.ports_dropdown.activated.connect(self.update_ui)

        top = QHBoxLayout()
        top.addWidget(QLabel("Port:"))
        top.addWidget(self.ports_dropdown, 1)
        top.addWidget(self.rescan_ports_button)
        top.addWidget(QLabel("Baudrate:"))
        top.addWidget(self.baudrates_dropdown)
        top.addWidget(self.connect_button)

        middle = QHBoxLayout()

        bottom = QHBoxLayout()
        self.examples_dropdown = QComboBox()
        self.rescan_examples_button = QToolButton()
        self.rescan_examples_button.setIcon(
            self.style().standardIcon(QStyle.StandardPixmap.SP_BrowserReload)
        )
        self.rescan_examples_button.setToolTip("Rescan examples")
        self.load_example_button = QPushButton("Load")
        self.start_streaming_button = QPushButton("Start")

        self.rescan_examples_button.clicked.connect(self.scan_examples)
        self.load_example_button.clicked.connect(self.load_example)
        self.start_streaming_button.clicked.connect(self.toggle_streaming)

        bottom.addWidget(QLabel("Example:"))
        bottom.addWidget(self.examples_dropdown, 1)
        bottom.addWidget(self.rescan_examples_button)
        bottom.addWidget(self.load_example_button)
        bottom.addWidget(self.start_streaming_button)

        page = QVBoxLayout()
        page.addLayout(top)
        page.addLayout(middle, 1)
        page.addLayout(bottom)

        central = QWidget()
        central.setLayout(page)
        self.setCentralWidget(central)

        self.progress_bar = QProgressBar()
        self.progress_bar.setFormat("Writing %v / %m (%p%)")
        self.progress_bar.setVisible(False)
        self.statusBar().addPermanentWidget(self.progress_bar)

        self.scan_ports()
        self.scan_examples()
        self.set_status("Ready")
        print("Ready")

    def closeEvent(self, event) -> None:
        self.disconnect_device()
        super().closeEvent(event)

    @property
    def connected(self) -> bool:
        return self.device is not None

    def set_status(self, message: str, timeout: int = 5000) -> None:
        self.statusBar().showMessage(message, timeout)

    def scan_examples(self) -> None:
        self.examples_dropdown.clear()
        for path in sorted(self.EXAMPLES_DIR.iterdir(), key=lambda p: p.name):
            if not (path.is_file() and path.name.endswith(".json")):
                continue
            try:
                with path.open(encoding="utf-8") as f:
                    example = json.load(f)
                    name = example.get("description") or path.name
                self.examples_dropdown.addItem(name, path)
            except (json.JSONDecodeError, KeyError) as e:
                self.set_status(f"Skipping {path.name}: {e}")
                print(f"Skipping {path.name}: {e}")

        if self.examples_dropdown.count() > 0:
            self.examples_dropdown.setCurrentIndex(0)
        self.set_status(f"Found {self.examples_dropdown.count()} example(s)")
        print(f"Found {self.examples_dropdown.count()} example(s)")

    def scan_ports(self) -> None:
        self.ports_dropdown.clear()
        for port in serial.tools.list_ports.comports():
            if port.manufacturer == "STMicroelectronics":
                self.ports_dropdown.addItem(str(port), port.device)
        if self.ports_dropdown.count() > 0:
            self.ports_dropdown.setCurrentIndex(0)
        self.set_status(f"Found {self.ports_dropdown.count()} device(s)")
        print(f"Found {self.ports_dropdown.count()} device(s)")
        self.update_ui()

    def send_command(self, command: bytes) -> bytes:
        if self.device is None:
            raise RuntimeError("Device not connected")
        self.device.write(command)
        return self.device.readline()

    def connect_device(self) -> None:
        port = self.ports_dropdown.currentData()
        baudrate = int(self.baudrates_dropdown.currentText())
        try:
            self.device = Serial(port, baudrate)
            while True:
                response = self.send_command(b"READY\r\n")
                self.set_status(f"READY: {response}")
                print(f"READY: {response}")
                if response == b"OK\r\n":
                    break
            assert self.send_command(b"PING\r\n") == b"PONG\r\n"
        except Exception as e:
            self.set_status(f"Failed: {e}")
            print(f"Failed: {e}")

            if self.device is not None:
                self.device.close()
            self.device = None
            return
        self.set_status("Connected")
        print("Connected")

    def disconnect_device(self) -> None:
        if self.device is not None:
            self.device.close()
            self.device = None
            self.set_status("Disconnected")
            print("Disconnected")

    def toggle_connection(self) -> None:
        if not self.connected:
            self.connect_device()
        else:
            self.disconnect_device()
        self.update_ui()

    @property
    def busy(self) -> bool:
        return self.load_worker is not None

    def on_load_progress(self, done) -> None:
        self.progress_bar.setValue(done)

    def on_load_status(self, status: str) -> None:
        self.set_status(status, 0)

    def on_load_finished(self) -> None:
        self.progress_bar.setVisible(False)
        self.load_worker = None
        self.set_status("Load finished")
        self.update_ui()

    def load_example(self) -> None:
        path = self.examples_dropdown.currentData()
        if path is None or self.busy:
            return

        try:
            with path.open(encoding="utf-8") as f:
                data = json.load(f)
                sensor = data["sensors"][0]
                assert "LSM6DSO16IS" in sensor["name"]
                configuration: list[dict] = sensor["configuration"]
                self.load_worker = LoadWorker(
                    self.device, self.send_command, configuration, self
                )
                self.load_worker.load_progress.connect(self.on_load_progress)
                self.load_worker.load_status.connect(self.on_load_status)
                self.load_worker.load_finished.connect(self.on_load_finished)
                self.progress_bar.setMaximum(len(configuration))
                self.progress_bar.setValue(0)
                self.progress_bar.setVisible(True)
                self.set_status("Loading ...")
                self.load_worker.start()

        except (json.JSONDecodeError, KeyError) as e:
            self.set_status(f"Failed to load example: {e}")
            print(f"Failed to load example: {e}")
            self.example_loaded = False
        self.update_ui()

    def toggle_streaming(self) -> None:
        if not self.streaming:
            self.start_streaming()
        else:
            self.stop_streaming()
        self.update_ui()

    def update_ui(self) -> None:
        self.connect_button.setEnabled(
            self.connected or self.ports_dropdown.currentData() is not None
        )
        self.connect_button.setText("Disconnect" if self.connected else "Connect")
        self.ports_dropdown.setEnabled(not self.connected)
        self.baudrates_dropdown.setEnabled(not self.connected)
        self.rescan_ports_button.setEnabled(not self.connected)
        self.load_example_button.setEnabled(self.connected)
        self.start_streaming_button.setEnabled(self.connected and self.example_loaded)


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
