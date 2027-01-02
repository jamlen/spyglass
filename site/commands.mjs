// What each command does, for help/commands.html. build.mjs checks the forms against Spyglass's own `help`.
export const groups = [
  {
    id: "camera",
    title: "The camera",
    commands: [
      {
        id: "acquire",
        form: "acquire",
        what: "Takes the sim's camera, where it is now. Spyglass can only follow an aircraft while it holds the camera.",
        note: "If you change view in the sim, Spyglass loses the camera and says so. Type <code>acquire</code> to take it back.",
      },
      {
        id: "acquire-view",
        form: "acquire [ICAO] <view>",
        what: "Takes the camera and moves it to one of your <a href=\"#views\">saved views</a>.",
        examples: [["acquire EGLL tower", "Take the camera at the view called tower at Heathrow"]],
      },
      { id: "release", form: "release", what: "Gives the camera back to the sim. Your saved views and settings stay." },
      {
        id: "position",
        form: "position <lat> <lon> [alt]",
        what: "Moves the camera to a latitude and longitude, in decimal degrees. The altitude is in metres above sea level. Leave it out to keep the current one.",
        examples: [["position 51.4718 -0.4654 116", "Above the middle of Heathrow, 116 m above sea level"]],
        note: "The direction and zoom stay as they were. West and south are negative.",
      },
    ],
  },
  {
    id: "views",
    title: "Saved views",
    intro:
      "Save the places you like to watch from, under an airport and a name. A view keeps the camera's position, direction and zoom. Names have up to 32 letters, digits, <code>-</code> and <code>_</code>. You can leave out the airport once you have named one, or when the camera is near an airport with saved views.",
    commands: [
      {
        id: "position-save",
        form: "position save [ICAO] <view>",
        what: "Saves what the camera shows now. Saving under a name you have used replaces that view.",
        examples: [["position save EGLL tower", "Save this view as tower, at Heathrow"]],
      },
      {
        id: "position-load",
        form: "position load [ICAO] <view>",
        what: "Moves the camera to a saved view.",
        examples: [
          ["position load EGLL tower", "Go to Heathrow's tower view"],
          ["pos load spotter-27l", "The same, shorter, at the airport you last named"],
        ],
        note: "In EuroScope you can also Ctrl+click the view's square on the radar screen.",
      },
      {
        id: "position-list",
        form: "position list [ICAO]",
        what: "Lists an airport's saved views, and marks the default one.",
        examples: [["position list EGLL", "List the views at Heathrow"]],
      },
      {
        id: "position-default",
        form: "position default [ICAO] <view>",
        what: "Marks a view as the airport's default, which <code>position list</code> shows. Until you choose, it is the first one you saved.",
      },
      {
        id: "position-rename",
        form: "position rename [ICAO] <old> <new>",
        what: "Gives a saved view another name. It stays the default if it was.",
        examples: [["position rename EGLL tower cab", "Call Heathrow's tower view cab instead"]],
      },
      { id: "position-delete", form: "position delete [ICAO] <view>", what: "Removes a saved view." },
      {
        id: "position-undo",
        form: "position undo",
        what: "Brings back the view you removed last, until you close Spyglass.",
        note: "This works in Spyglass's own window, not in EuroScope.",
      },
      {
        id: "position-import",
        form: "position import <zip>",
        what: "Adds the views in a zip file someone shared. The easy way is to drop the file on Spyglass's window and press Enter, with no command. Leave it zipped.",
        examples: [["position import C:\\Users\\me\\Downloads\\spyglass-views-EGLL.zip", "Add the views in that file"]],
        note: "Your own views are never changed. If you have another view with the same name, the new one gets a number, such as <code>tower-2</code>. This works in Spyglass's own window, not in EuroScope.",
      },
      {
        id: "position-export",
        form: "position export [ICAO]",
        what: "Puts an airport's saved views in a zip file in your Downloads folder, ready to share, such as on flightsim.to.",
        examples: [["position export EGLL", "Makes spyglass-views-EGLL.zip"]],
        note: "The file holds the views' airports, names and camera positions, and a short README on how to add them. This works in Spyglass's own window, not in EuroScope.",
      },
      {
        id: "position-export-all",
        form: "position export all",
        what: "Puts the saved views of every airport in one zip file.",
      },
    ],
  },
  {
    id: "following",
    title: "Following an aircraft",
    intro: "In EuroScope, Ctrl+click does this: once to follow an aircraft, and again on the same one to stop.",
    commands: [
      {
        id: "track",
        form: "track <callsign>",
        what: "Points the camera at that aircraft and keeps it there.",
        examples: [["track BAW31A", "Follow BAW31A"]],
        note: "Spyglass stops following an aircraft once it is more than 5 NM from the camera and moving away. <code>range</code> changes that distance.",
      },
      { id: "none", form: "none", what: "Stops following. The camera goes back to the view it had." },
      {
        id: "range",
        form: "range <NM>",
        what: "Sets how far an aircraft can fly from the camera before Spyglass stops following it, from 1 to 20 NM. It starts at 5, and Spyglass remembers your choice.",
        examples: [["range 10", "Follow aircraft out to 10 NM"]],
        note: "An aircraft beyond the range is still followed while it is coming towards the camera.",
      },
      {
        id: "cinematic",
        form: "cinematic on|off",
        what: "<code>on</code> swings the camera across to a new aircraft. <code>off</code> jumps straight to it. It starts on, and Spyglass remembers your choice.",
      },
      {
        id: "cinematic-speed",
        form: "cinematic <deg/s>",
        what: "Sets the fastest the camera swings to a new aircraft, from 10 to 120 degrees a second. It starts at 30. The zoom speeds up or slows down with it. A move to a nearby aircraft is always shorter than one to an aircraft further round.",
        examples: [
          ["cinematic 60", "Swing twice as fast"],
          ["cinematic 15", "Swing slowly, such as for a video"],
        ],
        note: "This turns <code>cinematic</code> on. Spyglass remembers the speed, also after <code>cinematic off</code>.",
      },
      {
        id: "voice",
        form: "voice on|off",
        what: "Moves the camera to whichever aircraft is transmitting, on the frequencies you receive in TrackAudio. TrackAudio must be running on the same PC. With the older Audio for VATSIM client instead, load the RDF plugin in EuroScope, next to Spyglass's. It is off when Spyglass starts.",
        examples: [
          ["voice on", "Go to each aircraft near the camera as its pilot talks"],
          ["voice off", "Stay on the aircraft followed now"],
        ],
        note: "The camera doesn't leave an aircraft that is still transmitting. If you choose an aircraft yourself, the camera stays on it until you type <code>none</code>. Controllers, ATIS and pilots who use text don't move it.",
      },
      {
        id: "voice-time",
        form: "voice <seconds>",
        what: "Sets the shortest time the camera stays on an aircraft before it goes to the next one that transmits, from 1 to 60 seconds. It starts at 4.",
        examples: [
          ["voice 10", "Stay at least 10 seconds on each aircraft"],
          ["voice 2", "Keep up with a busy frequency"],
        ],
        note: "This turns <code>voice</code> on. Spyglass remembers the time, also after <code>voice off</code>.",
      },
    ],
  },
  {
    id: "zoom",
    title: "Zoom and framing",
    commands: [
      {
        id: "autozoom",
        form: "autozoom off|wide|spotter",
        what: "Zooms as the aircraft's distance changes, so that it stays a good size in the picture. It is off when Spyglass starts.",
        examples: [
          ["autozoom wide", "Keep the aircraft in view with plenty of room around it"],
          ["autozoom spotter", "The same, but close up"],
          ["autozoom off", "Keep the view's own zoom"],
        ],
        note: "The zoom keys, Ctrl+Page Up and Ctrl+Page Down, turn auto-zoom off.",
      },
      {
        id: "reset",
        form: "reset",
        what: "Puts the aircraft back in the centre of the picture, after you have moved it with the look keys. The offset otherwise stays when you switch aircraft.",
      },
    ],
  },
  {
    id: "labels",
    title: "Labels",
    intro:
      "Labels are drawn in the sim's picture, on Windows only. <a href=\"{{root}}help/getting-started.html#labels\">How to set them up</a>.",
    commands: [
      {
        id: "labels-mode",
        form: "labels off|on|active|all",
        what: "Chooses which aircraft have a label. They start off, and Spyglass remembers your choice.",
        examples: [
          ["labels on", "Only the aircraft you follow"],
          ["labels all", "Also every aircraft in view within 3 NM of the camera, or 10 NM if it is in the air"],
          ["labels active", "The same, without the parked ones"],
          ["labels off", "None"],
        ],
      },
      {
        id: "labels-style",
        form: "labels card|radar",
        what: "Chooses what a label shows. Spyglass remembers your choice.",
        examples: [
          ["labels card", "Callsign, airline, route, type, altitude and distance"],
          ["labels radar", "A controller's label: wake category, altitude in hundreds of feet, type and distance, with an arrow for a climb or descent"],
        ],
      },
      {
        id: "labels-look",
        form: "labels auto|day|night",
        what: "Chooses light or dark labels. Spyglass remembers your choice.",
        examples: [
          ["labels auto", "Dark when it is night in the sim"],
          ["labels day", "Always light"],
          ["labels night", "Always dark"],
        ],
      },
    ],
  },
  {
    id: "other",
    title: "Everything else",
    commands: [
      {
        id: "status",
        form: "status",
        what: "Shows what Spyglass is doing: the camera, the view, auto-zoom, framing, labels, the aircraft it follows and the sim it is connected to. Start here when something looks wrong.",
      },
      {
        id: "radar",
        form: "radar on|off",
        what: "Shows or hides the camera and your saved views on EuroScope's radar screen. Your choice is remembered. Ctrl+click on aircraft works either way.",
        note: "Only in EuroScope.",
      },
      {
        id: "ui",
        form: "ui on|off",
        what: "Opens or closes Spyglass's own window, on Windows and the Mac: a map, the aircraft nearby, your saved views and the settings. It starts off, and Spyglass remembers your choice for the next time it starts.",
        examples: [
          ["ui on", "Open the window, now and each time Spyglass starts"],
          ["ui off", "Close the window and carry on without it"],
        ],
        note: "Closing the window itself also closes Spyglass.",
      },
      {
        id: "phone",
        form: "phone [on|off|forget]",
        what: "Shows Spyglass on a phone or tablet too, in its browser, with nothing to install. Spyglass gives you an address to open and a code of six digits to type there. In Spyglass's window, Phone at the top also shows a picture to point your phone's camera at. It starts off, and Spyglass remembers your choice.",
        examples: [
          ["phone on", "Let phones and tablets connect, and show the address and a code"],
          ["phone", "Show a new code, for another device"],
          ["phone forget", "Make every device need a code again"],
          ["phone off", "Let none connect"],
        ],
        note: "Both have to be on the same home network. The first time, Windows asks whether Spyglass may use the network: allow private networks. If the page doesn't open, check that in Windows Security, under Firewall. What is sent isn't encrypted, so use it only on a network you trust. It can't be used from EuroScope.",
      },
      {
        id: "click",
        form: "click ctrl|alt|shift",
        what: "Sets the key to hold when you click an aircraft or a saved view on EuroScope's radar screen. It is Ctrl until you change it. If Ctrl is your push-to-talk key, use <code>click alt</code>. Your choice is remembered.",
        note: "Only in EuroScope.",
      },
      {
        id: "quit",
        form: "quit",
        what: "Gives the camera back and closes Spyglass.",
        note: "Only in Spyglass's own window.",
      },
    ],
  },
];
