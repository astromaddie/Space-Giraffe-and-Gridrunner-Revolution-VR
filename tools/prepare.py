from pathlib import Path
import sys

from edits import adapt
from fetch import collection, write

root = Path(__file__).resolve().parents[1]
build = Path(sys.argv[1])
for app, folder, pin in [
    ("SpaceGiraffe", "src/sg/", ("Tempest", "3532b9f6c291790b5760d428f57a32282e935a90",
        "a25bb754add07b2bd05ecd3e83dd040a2dd393fdbc82a585aacb280b8afbe7e8")),
    ("Gridrunner", "src/grrev/", ("Gridrunner", "56f066435680b1faab7f1dd80805dc073faa234b",
        "fc4453cc73697aae1b8615dccbae39cc86e58c6515a14436862e2ad3314252f6")),
]:
    out = build / app
    paths = {folder + "d3d9_proxy.cpp", folder + "d3d9_proxy.def"}
    if app == "Gridrunner":
        paths.add("LICENSE")
    for name, data in collection(build, *pin, paths):
        if name.endswith(".cpp"):
            data = adapt(app, data)
        write(out / Path(name).name, data)

    for path in (root / "shared").iterdir():
        if not path.is_file():
            continue
        text = path.read_text(encoding="utf-8")
        if app == "Gridrunner":
            text = text.replace("SpaceGiraffePC.exe", "GridRunnerRev_PC.exe")
            text = text.replace("SpaceGiraffeVR", "GridrunnerRevolutionVR")
            text = text.replace("Space Giraffe VR", "Gridrunner Revolution VR").replace("27800", "27810")
            if path.name == "pad.inl":
                # Route the emulated pad through the game's own menu handling too.
                start = text.index("        return DI_OK;\n    }\n    HRESULT STDMETHODCALLTYPE GetDeviceData")
                text = text[:start] + "        VirtualPad(this);\n        return ProcessPad(this,n,data,DI_OK);" + text[text.index("\n", start):]
        write(out / path.name, text)
