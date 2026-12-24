"""Writes down what people did, to learn from a play test.

One JSON object per line, each with "at", the time, and "event":

    start     the simulator started
    join      a phone said who it is. "player" is the same whenever that phone
              returns, and "device" is its browser
    leave     a connection ended. "seconds" is how long it lasted
    full      a phone was turned away, as too many were connected
    slow      a connection was dropped, as it was too far behind
    do        someone sat down, moved, left and so on; "did" is their message
    refused   the hub said no; "code" is why
    table     a table as one player saw it, whenever it changed

Notes are left out, and so are the tokens that prove who a phone is.
"""

import hashlib
import json
import sys
from datetime import datetime
from time import monotonic

ACTIONS = {"open", "sit", "leave", "act", "start", "free", "bot", "close"}


class PlayLog:
    def __init__(self, path):
        path.parent.mkdir(parents=True, exist_ok=True)
        self.file = path.open("a", encoding="utf-8")
        self.phones = {}  # by client: device, when it connected, player
        self.tables = {}  # the last version seen, by game and seat
        self.write("start")

    def write(self, event, **details):
        line = json.dumps({"at": datetime.now().isoformat(timespec="milliseconds"), "event": event, **details}, ensure_ascii=False)
        try:
            self.file.write(line + "\n")
            self.file.flush()
        except OSError as error:  # a full disk must not stop the games
            print(f"Could not write the play log: {error}", file=sys.stderr)

    def opened(self, client, address, device):
        self.phones[client] = {"address": address, "device": device, "since": monotonic(), "player": None}

    def closed(self, client):
        phone = self.phones.pop(client)
        self.write("leave", client=client, player=phone["player"], seconds=round(monotonic() - phone["since"]))

    def full(self, address, device):
        self.write("full", address=address, device=device)

    def slow(self, client):
        self.write("slow", client=client, player=self.phones[client]["player"])

    def received(self, client, text):
        try:
            message = json.loads(text)
            kind = message["t"]
        except (ValueError, TypeError, KeyError):
            return  # the core refuses it, which is logged
        phone = self.phones[client]
        if kind == "hello":
            phone["player"] = hashlib.sha256(str(message.get("token")).encode()).hexdigest()[:8]
            self.write("join", client=client, player=phone["player"], name=message.get("name"), address=phone["address"], device=phone["device"])
        elif isinstance(kind, str) and kind in ACTIONS:
            self.write("do", client=client, player=phone["player"], did=message)

    def sent(self, client, text):
        message = json.loads(text)
        if message["t"] == "error":
            self.write("refused", client=client, player=self.phones[client]["player"], code=message["code"])
        elif message["t"] == "room":
            # Everyone watching is sent the same table, often more than once.
            place = message["game"], message["you"]
            if self.tables.get(place) == message["v"]:
                return
            self.tables[place] = message["v"]
            del message["t"], message["legal"]
            self.write("table", **message)
