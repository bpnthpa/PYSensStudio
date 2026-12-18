from PySide6.QtCore import QThread, Signal


class LoadWorker(QThread):
    load_finished = Signal(bool)
    load_status = Signal(str)
    load_progress = Signal(int)

    def __init__(self, device, send_command, configuration, parent=None):
        super().__init__(parent)
        self.device = device
        self.send_command = send_command
        self.configuration = configuration

    def run(self):
        # starttime = monotonic()
        self.load_status.emit("Load started")
        self.load_progress.emit(0)
        try:
            configuration = self.configuration
            for index, item in enumerate(configuration):
                if "comment" in item:
                    self.load_status.emit(f"Comment: {item['comment']}")
                elif "type" in item:
                    match item["type"]:
                        case "write":
                            command = f"WRITE {item['address']} {item['data']}"
                        case "delay":
                            command = f"DELAY {item['data']}"
                        case _:
                            raise ValueError(f"Unknown op: {item['type']}")
                    command += "\r\n"
                    # print(command)
                    response = self.send_command(command.encode())
                    # print(f": {response} \r\n")
                    if response != b"OK\r\n":
                        self.load_status.emit(
                            f"Command failed: {command.encode()} -> {response.encode()}"
                        )
                        raise RuntimeError(
                            f"Command failed: {command.encode()} -> {response.encode()}"
                        )

                self.load_progress.emit(index)
                # if(monotonic() - starttime > 1):
                #    self.load_progress.emit(index)
                #    starttime = monotonic()
            self.load_status.emit("Load finished")
            self.load_finished.emit(True)
        except Exception as e:
            self.load_status.emit(f"Load error: {e}")
            self.load_finished.emit(False)


class StreamWorker(QThread):
    stream_stopped = Signal()
    stream_status = Signal(str)
    stream_data = Signal(bytes)

    def __init__(self, device, send_command, parent=None):
        super().__init__(parent)
        self.device = device
        self.send_command = send_command

    def run(self):
        try:
            assert self.send_command(b"START\r\n") == b"OK\r\n"
            while not self.isInterruptionRequested():
                data = self.device.read(17 + 6 + 12 + 2)  # requires robustness check
                if not data.endswith(b"\r\n"):
                    continue
                self.stream_data.emit(data)
            response = self.send_command(b"STOP\r\n")
            while True:
                if response == b"OK\r\n":
                    break
                print(f"Discard {response}")
                response = self.device.readline()
        except Exception as e:
            self.stream_status.emit(f"Streaming error: {e}")
            print(f"Streaming error: {e}")
        finally:
            self.stream_stopped.emit()
