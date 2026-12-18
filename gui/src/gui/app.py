import json
import struct
import sys
from collections import deque
from importlib.resources import files

import numpy as np
import serial
import serial.tools.list_ports
from pyqtgraph import GraphicsLayoutWidget
from pyqtgraph import opengl as gl
from PySide6.QtCore import Qt, QTimer
from PySide6.QtGui import QMatrix4x4, QQuaternion
from PySide6.QtWidgets import (
    QApplication,
    QComboBox,
    QHBoxLayout,
    QLabel,
    QMainWindow,
    QProgressBar,
    QPushButton,
    QSplitter,
    QStyle,
    QToolButton,
    QVBoxLayout,
    QWidget,
)
from serial import Serial

import gui
from gui.worker import LoadWorker, StreamWorker

DEBUG = True


def dprint(message: str) -> None:
    if DEBUG:
        print(message)


class MainWindow(QMainWindow):
    BAUDRATES = (115200,)
    EXAMPLES_DIR = files(gui) / "examples"

    PACKET_STRUCT = struct.Struct("<4fB3h3h3h")
    HISTORY = 500
    REDRAW_FREQUENCY = 30  # in Hz

    MAG_ACCURACY_LABELS = (
        {"label": "Uncalibrated", "color": "#e74c3c"},
        {"label": "Poor", "color": "#e67e22"},
        {"label": "Good", "color": "#f1c40f"},
        {"label": "Best", "color": "#2ecc40"},
    )

    def __init__(self) -> None:
        super().__init__()

        self.example_loaded: bool = False
        self.device: Serial | None = None
        self.load_worker: LoadWorker | None = None
        self.stream_worker: StreamWorker | None = None

        self.mag_accuracy = 0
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

        def box_mesh(l: float, b: float, h: float) -> gl.MeshData:

            x, y, z = l / 2, b / 2, h / 2
            verts = np.array(
                [
                    [-x, -y, -z],
                    [x, -y, -z],
                    [x, y, -z],
                    [-x, y, -z],
                    [-x, -y, z],
                    [x, -y, z],
                    [x, y, z],
                    [-x, y, z],
                ]
            )
            faces = np.array(
                [
                    [0, 1, 2],
                    [0, 2, 3],
                    [4, 6, 5],
                    [4, 7, 6],  # bottom, top
                    [0, 4, 5],
                    [0, 5, 1],
                    [1, 5, 6],
                    [1, 6, 2],  # sides
                    [2, 6, 7],
                    [2, 7, 3],
                    [3, 7, 4],
                    [3, 4, 0],
                ]
            )
            return gl.MeshData(vertexes=verts, faces=faces)

        middle = QVBoxLayout()
        self.view3d = gl.GLViewWidget()
        # self.board = gl.GLBoxItem()
        m = 4.0

        view3d_axes = gl.GLAxisItem()
        view3d_axes.setSize(m + 1, m + 1, m + 1)  # length of each axis

        self.box = gl.GLMeshItem(
            meshdata=box_mesh(m, m, m),
            smooth=False,
            color=(1, 0, 0, 1),
            shader="shaded",
        )
        self.box_axes = gl.GLAxisItem()
        self.box_axes.setSize(m + 0.5, m + 0.5, m + 0.5)  # length of each axis
        self.quaternion = QQuaternion(1.0, 0.0, 0.0, 0.0)
        self.mag_accuracy = 0
        grid = gl.GLGridItem()
        grid.setSize(10, 10)  # total width and depth
        grid.translate(0, 0, -m)  # move it below the board

        self.view3d.addItem(view3d_axes)
        self.view3d.addItem(self.box_axes)
        self.view3d.addItem(grid)

        ## self.board = gl.GLMeshItem(
        ##     meshdata=box_mesh(2.0, 1.2, 0.15),
        ##     color=(0.2, 0.6, 1.0, 1.0),
        ##     shader="shaded",
        ##     smooth=False,
        ## )
        self.view3d.addItem(self.box)

        self.viewPlots = GraphicsLayoutWidget()
        self.plots = {}
        self.queues = {}
        first_plot = None
        for row, (name, title) in enumerate(
            [("acc", "Acc [g]"), ("gyro", "Gyro [dps]"), ("mag", "Mag [gauss]")]
        ):
            plot = self.viewPlots.addPlot(row=row, col=0, title=title)
            plot.showGrid(x=True, y=True)
            if first_plot is None:
                first_plot = plot
            else:
                plot.setXLink(first_plot)
            self.plots[name] = [plot.plot(pen=c) for c in "byg"]  # 3 plots
            self.queues[name] = [
                deque(maxlen=self.HISTORY) for _ in range(3)
            ]  # 3 queues for x, y, z data

        splitter = QSplitter(Qt.Orientation.Horizontal)
        splitter.addWidget(self.view3d)
        splitter.addWidget(self.viewPlots)

        self.mag_dot = QLabel()
        self.mag_dot.setFixedSize(10, 10)
        self.mag_text = QLabel()

        mag_row = QHBoxLayout()
        mag_row.setSpacing(6)
        mag_row.addWidget(QLabel("Mag:"))
        mag_row.addWidget(self.mag_dot)
        mag_row.addWidget(self.mag_text)
        mag_row.addStretch()

        middle.addLayout(mag_row)
        middle.addWidget(splitter, 1)

        self.redraw_timer = QTimer(self)
        self.redraw_timer.setInterval(1000 // self.REDRAW_FREQUENCY)
        self.redraw_timer.timeout.connect(self.redraw)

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
            self.device = Serial(port, baudrate, timeout=1)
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
        return self.loading or self.streaming

    @property
    def loading(self) -> bool:
        return self.load_worker is not None

    def on_load_progress(self, done) -> None:
        self.progress_bar.setValue(done)

    def on_load_status(self, status: str) -> None:
        self.set_status(status, 0)

    def on_load_finished(self, success: bool) -> None:
        self.progress_bar.setVisible(False)
        self.load_worker.deleteLater()
        self.load_worker = None
        if success:
            self.set_status("Load finished")
            self.example_loaded = True
            self.set_status("Loaded successfully")
        else:
            self.set_status("Load failed")
            self.example_loaded = False
            self.set_status("Load failed")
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

        except Exception as e:
            self.set_status(f"Failed to load example: {e}")
            print(f"Failed to load example: {e}")
            self.example_loaded = False
        self.update_ui()

    @property
    def streaming(self) -> bool:
        return self.stream_worker is not None

    def start_streaming(self) -> None:
        if self.busy:
            return

        self.stream_worker = StreamWorker(self.device, self.send_command, self)
        self.stream_worker.stream_status.connect(self.on_stream_status)
        self.stream_worker.stream_data.connect(self.on_stream_data)
        self.stream_worker.stream_stopped.connect(self.on_stream_stopped)

        self.redraw_timer.start()
        self.stream_worker.start()

    def on_stream_status(self, status: str) -> None:
        self.set_status(status, 0)

    def on_stream_data(self, data: bytes) -> None:
        print(f"Received stream data: {data}")
        (
            x,
            y,
            z,
            w,
            accuracy,
            mag_x,
            mag_y,
            mag_z,
            gyro_x,
            gyro_y,
            gyro_z,
            acc_x,
            acc_y,
            acc_z,
        ) = self.PACKET_STRUCT.unpack(data[0 : 17 + 6 + 12])
        self.quaternion = QQuaternion(w, x, y, z)
        self.mag_accuracy = accuracy

        mag_gyro_acc = {
            "mag": (mag_x, mag_y, mag_z),
            "gyro": (gyro_x, gyro_y, gyro_z),
            "acc": (acc_x, acc_y, acc_z),
        }

        for name, xyz in mag_gyro_acc.items():
            for queue, value in zip(self.queues[name], xyz):
                queue.append(value)

    def redraw(self) -> None:
        m = QMatrix4x4()
        m.rotate(self.quaternion.normalized())
        self.box.setTransform(m)
        self.box_axes.setTransform(m)

        self.update_mag_accuracy()

        for name, plot in self.plots.items():
            for queue, graph in zip(self.queues[name], plot):
                graph.setData(queue)

    def on_stream_stopped(self) -> None:
        self.redraw_timer.stop()
        self.stream_worker.deleteLater()
        self.stream_worker = None
        self.set_status("Streaming stopped")
        print("Streaming stopped")
        self.update_ui()

    def stop_streaming(self) -> None:
        if self.stream_worker is not None:
            self.stream_worker.requestInterruption()

    def toggle_streaming(self) -> None:
        if not self.streaming:
            self.start_streaming()
        else:
            self.stop_streaming()
        self.update_ui()

    def update_mag_accuracy(self) -> None:
        info = self.MAG_ACCURACY_LABELS[self.mag_accuracy]
        self.mag_dot.setStyleSheet(f"background: {info['color']}; border-radius: 5px;")
        self.mag_text.setText(
            info["label"].capitalize()
        )  # "Uncalibrated", not all caps

    def update_ui(self) -> None:

        self.connect_button.setEnabled(
            self.connected or self.ports_dropdown.currentData() is not None
            # and not self.busy
        )
        self.connect_button.setText("Disconnect" if self.connected else "Connect")
        self.ports_dropdown.setEnabled(not self.connected)
        self.baudrates_dropdown.setEnabled(not self.connected)
        self.rescan_ports_button.setEnabled(not self.connected)
        self.load_example_button.setEnabled(self.connected and not self.busy)
        self.start_streaming_button.setEnabled(self.connected and not self.loading)
        self.start_streaming_button.setText("Start" if not self.streaming else "Stop")
        self.update_mag_accuracy()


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
