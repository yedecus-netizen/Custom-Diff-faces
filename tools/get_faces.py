# Downloads the face images, trims empty borders and writes resources/ and logo.png.
import io, pathlib, urllib.request
from PIL import Image

W = "https://static.wikia.nocookie.net/geometry-dash-fan-ideas/images/"
S = "/revision/latest/scale-to-width-down/1000?cb="
FACES = {
    "nightmare": W + "c/c4/Strenuous_Demon.png" + S + "20241128181546",
    "apocalyptic": W + "d/d6/Treachery_Demon_-_MrSpecter.png" + S + "20250224155104",
    "infernal": W + "6/6a/Ultimate_Demon_%28Better%29.png" + S + "20241126070354",
    "tsadarado": W + "d/d0/Toxic_Demon.png" + S + "20241108115344",
    "eternal": W + "3/3e/Psychic_Demon.png" + S + "20241126070706",
    "uncle": "https://i.postimg.cc/nhrH74rV/Uncle-Demon-SVG.png",
    "grandpa": W + "6/6a/Grandpa_Demon.png" + S + "20240409163815",
    "ultimate": W + "f/f8/Great_Great_Great_Grandpa_Demon_%28WolfCube_Style%29.png" + S + "20241215080454",
    "hardest": W + "0/0a/Great%5E13_Grandpa_Demon.png" + S + "20250128233115",
}
root = pathlib.Path(__file__).resolve().parent.parent
(root / "resources").mkdir(exist_ok=True)
for name, url in FACES.items():
    request = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
    data = urllib.request.urlopen(request, timeout=60).read()
    image = Image.open(io.BytesIO(data)).convert("RGBA")
    box = image.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox()
    image = image.crop(box)
    image.thumbnail((256, 256), Image.LANCZOS)
    image.save(root / "resources" / f"{name}.png")
    print(name, image.size)
    if name == "hardest":
        icon = Image.new("RGBA", (336, 336))
        big = image.resize((round(image.width * 320 / max(image.size)), round(image.height * 320 / max(image.size))), Image.LANCZOS)
        icon.paste(big, ((336 - big.width) // 2, (336 - big.height) // 2))
        icon.save(root / "logo.png")
