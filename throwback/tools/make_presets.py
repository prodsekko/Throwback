#!/usr/bin/env python3
"""Generates Resources/factory_presets.json (the 100 factory presets).

Each preset lists only what differs from the plugin defaults; the plugin
fills in the rest. Keep names in sync with the preset list document.

Abbreviations: am=amount, bk=backifier, mx=mix, bl=blur, pf=profile,
ps=personality, sy=syncMode, dv=division, hu=humanize, mg=maxGens,
co=collision, cm=collMode, ca=collAmount, cp=collProb, mu=mutation,
sc=saveColl, se=sensitivity, ms=memSize, mm=maxMemories, mv=maxVoices,
xf=crossfade, rn=randomness, ag=aging, pi=pitchInst, sa=saturation,
te=temporal, di=digital, lc=lowCut, dd=dynDrift, wd=width, og=outGain, pt=pitch
"""
import json, os

KEYS = dict(am="amount", bk="backifier", mx="mix", bl="blur", pf="profile", ps="personality",
            sy="syncMode", dv="division", hu="humanize", mg="maxGens", co="collision", cm="collMode",
            ca="collAmount", cp="collProb", mu="mutation", sc="saveColl", se="sensitivity", ms="memSize",
            mm="maxMemories", mv="maxVoices", xf="crossfade", rn="randomness", ag="aging", pi="pitchInst",
            sa="saturation", te="temporal", di="digital", lc="lowCut", dd="dynDrift", wd="width",
            og="outGain", pt="pitch")

P = []
def p(cat, name, src, inten, desc, **kw):
    P.append(dict(name=name, category=cat, source=src, intensity=inten, description=desc,
                  params={KEYS[k]: v for k, v in kw.items()}))

C1 = "Aged & Vintage"
p(C1, "Grandpa Lead", "Lead", "Subtle", "Lead limpio envejecido, cálido y apenas inestable, sin perder la melodía",
  am=.3, bk=.45, mx=.35, bl=.15, pf="WARM", ps="ORGANIC", ag=.7, sa=.6, pi=.3, te=.15, di=.1, mg=4)
p(C1, "Vintage Kiss", "Keys", "Subtle", "Teclados con menos brillo y más cuerpo, como grabados en los 70",
  am=.35, bk=.4, mx=.4, bl=.2, pf="WARM", ps="ORGANIC", ag=.65, sa=.55, pi=.25, te=.1, di=.05)
p(C1, "Dusty Sample", "Sample", "Medium", "Polvo y calidez para un sample completo, con recuerdos muy discretos",
  am=.3, bk=.55, mx=.4, pf="WARM", ag=.7, sa=.5, te=.25, di=.3, ms=.6)
p(C1, "Sunday Morning Record", "Sample", "Medium", "Tono de disco de soul viejo: agudos suaves y saturación cálida",
  am=.4, bk=.5, mx=.45, bl=.2, pf="WARM", ps="ORGANIC", ag=.75, sa=.7, pi=.35, lc=.15, og=-1)
p(C1, "Faded Photograph", "Any", "Subtle", "El más leve de todos: solo pierde brillo y gana calidez",
  am=.2, bk=.3, mx=.25, bl=.1, pf="WARM", ag=.6, sa=.35, pi=.1, te=0, di=0, mg=2)
p(C1, "Attic Find", "Sample", "Strong", "Como un loop encontrado en una cinta del desván: desgaste claro",
  am=.55, bk=.75, mx=.6, pf="WARM", ag=.8, sa=.6, pi=.5, te=.45, di=.35, mg=8)
p(C1, "Granny's Radio", "Vocal / lead", "Strong", "Radio de válvulas: sonido estrecho, saturado y algo inestable",
  am=.5, bk=.7, mx=.65, bl=.1, pf="CUSTOM", ag=.85, sa=.75, pi=.45, te=.2, di=.25, lc=.75, og=-2)
p(C1, "Sepia Strings", "Strings / pad", "Medium", "Cuerdas y pads apagados y cálidos con ecos lejanos",
  am=.45, bk=.5, mx=.5, bl=.45, pf="WARM", ps="DREAMY", ag=.7, sa=.4, pi=.35, ms=.75)
p(C1, "Velvet Dust", "Drums", "Subtle", "Calidez y transitorios suavizados para baterías y loops",
  am=.25, bk=.4, mx=.3, bl=.1, pf="WARM", ps="ORGANIC", ag=.75, sa=.55, pi=.05, te=.1, ms=.3, og=-1)
p(C1, "Yesterday's Mix", "Mix", "Subtle", "Para el bus de mezcla: envejecimiento global muy controlado",
  am=.15, bk=.3, mx=.2, bl=.15, pf="WARM", ag=.55, sa=.45, pi=.15, te=.05, di=.05, mv=2, mg=3)

C2 = "Ghost & Memory"
p(C2, "Ghostbuster", "Piano", "Medium", "Notas fantasma que permanecen después de tocar",
  am=.55, bk=.4, mx=.55, bl=.45, pf="DREAMY", ps="DREAMY", ag=.55, pi=.4, ms=.6, mv=5)
p(C2, "Memory Trail", "Any", "Medium", "Ecos rítmicos que se desgastan un poco más en cada repetición",
  am=.6, bk=.55, mx=.5, bl=.2, pf="WARM", ps="ORGANIC", sy="SYNC", dv="1/8", mg=8, ms=.35)
p(C2, "Forgotten Totem", "Keys / lead", "Medium", "Fragmentos que vuelven compases después, casi irreconocibles",
  am=.35, bk=.7, mx=.5, bl=.35, pf="DREAMY", ag=.7, pi=.55, te=.3, mg=9, ms=.55)
p(C2, "Second Voice", "Vocal", "Medium", "Una capa fantasma responde a la voz como un coro lejano",
  am=.5, bk=.45, mx=.5, bl=.5, pf="DREAMY", ps="DREAMY", pi=.45, ms=.7, wd=1.4)
p(C2, "Echoes Upstairs", "Any", "Subtle", "Ecos apagados, como oídos desde otra habitación",
  am=.45, bk=.5, mx=.35, bl=.3, pf="CUSTOM", ps="ORGANIC", ag=.9, sa=.2, pi=.15, te=.05, di=0, lc=.3)
p(C2, "Haunted Loop", "Loop", "Strong", "Cada vuelta del loop trae recuerdos de una generación más vieja",
  am=.7, bk=.7, mx=.6, bl=.3, pf="WARM", mg=10, mm=12, ag=.7, sa=.5, pi=.5, te=.4)
p(C2, "Déjà Vu", "Melodies", "Subtle", "Repite una frase 2–4 compases después, casi idéntica",
  am=.3, bk=.2, mx=.45, bl=.1, pf="WARM", ps="ORGANIC", sy="SYNC", dv="1/4", hu=.05, rn=.1, ms=.85, mg=2)
p(C2, "Whisper Back", "Vocal / pad", "Subtle", "Fantasmas muy bajos que solo se notan cuando la fuente se calla",
  am=.4, bk=.4, mx=.25, bl=.6, pf="DREAMY", ps="DREAMY", ag=.6, pi=.35, ms=.6)
p(C2, "Old Letters", "Keys / guitar", "Medium", "Recuerdos largos y lentos con algo de pitch drift, nostálgicos",
  am=.4, bk=.55, mx=.5, bl=.4, pf="WARM", ps="DREAMY", ms=.9, pi=.65, ag=.6, dd=.2)
p(C2, "Afterimage", "Any", "Medium", "El recuerdo sigue sonando largo rato tras cortar el audio",
  am=.5, bk=.45, mx=.5, bl=.6, pf="DREAMY", ps="DREAMY", ms=.8, mv=6, pi=.4)

C3 = "Dreamy & Atmospheric"
p(C3, "Dream Memory", "Pad / sample", "Medium", "Textura difusa llena de fragmentos del audio",
  am=.6, bk=.45, mx=.55, bl=.65, pf="DREAMY", ps="DREAMY", ms=.6, mv=6, pi=.5)
p(C3, "Clouded Keys", "Keys", "Subtle", "Teclas envueltas en niebla, con ataques suavizados",
  am=.4, bk=.35, mx=.4, bl=.55, pf="DREAMY", ps="DREAMY", ag=.6, pi=.3, sa=.3)
p(C3, "Distant Atmosphere", "Any", "Strong", "Capa ambiental lejana que vive detrás de la fuente",
  am=.75, bk=.55, mx=.6, bl=.85, pf="DREAMY", ps="DREAMY", ms=.9, mv=7, ag=.8, wd=1.6)
p(C3, "Morning Fog", "Pad", "Medium", "Mucho BLUR, ecos lentos y calidez: ambiente tranquilo",
  am=.5, bk=.4, mx=.5, bl=.8, pf="WARM", ps="DREAMY", sy="FREE", ag=.65, sa=.4, pi=.3)
p(C3, "Underwater Memories", "Any", "Strong", "Agudos muy apagados y ondulaciones lentas, como bajo el agua",
  am=.6, bk=.75, mx=.6, bl=.6, pf="CUSTOM", ps="DREAMY", ag=1.0, pi=.85, sa=.2, te=.1, di=0, dd=.15)
p(C3, "HalfAsleep", "Keys / guitar", "Medium", "Recuerdos estirados con wow lento, entre sueño y vigilia",
  am=.5, bk=.5, mx=.5, bl=.55, pf="DREAMY", ps="DREAMY", pi=.75, ms=.75)
p(C3, "Cathedral of Dust", "Pad / vocal", "Strong", "Superposición densa de fragmentos con cola muy larga",
  am=.8, bk=.55, mx=.6, bl=1.0, pf="DREAMY", ps="DREAMY", mv=8, mm=12, ms=.8, wd=1.5, og=-1)
p(C3, "Lullaby Box", "High melodies", "Medium", "Caja de música lejana: brillo frágil y wow suave",
  am=.45, bk=.5, mx=.5, bl=.45, pf="CUSTOM", ps="ORGANIC", ag=.3, pi=.6, sa=.15, te=.05, di=.35, lc=.45)
p(C3, "Golden (s)Hour", "Pad", "Subtle", "Atmósfera cálida para pads y acordes, sin perder definición",
  am=.4, bk=.3, mx=.4, bl=.45, pf="WARM", ps="DREAMY", ag=.5, sa=.55, pi=.25)
p(C3, "Daydream drunk", "Any", "Strong", "Convierte cualquier fuente en un pad sostenido de recuerdos",
  am=.9, bk=.5, mx=.7, bl=.9, pf="DREAMY", ps="DREAMY", mv=8, ms=1.0, rn=.6, wd=1.6, og=-1)

C4 = "Broken & Glitch"
p(C4, "LaCassette", "Sample", "Strong", "Cinta dañada: irregularidades, pequeños cortes y desgaste",
  am=.6, bk=.7, mx=.6, bl=.15, pf="BROKEN", ps="UNSTABLE", ag=.6, pi=.6, te=.75, di=.3, mg=8)
p(C4, "Digital Decay", "Any", "Strong", "Bitcrush y bajada de sample rate que empeoran en cada generación",
  am=.6, bk=.75, mx=.55, pf="CUSTOM", ag=.3, pi=.15, sa=.3, te=.2, di=1.0, mg=10)
p(C4, "Glitch Memory", "Drums / vocal", "Experimental", "Fragmentos que saltan, se repiten y se cortan",
  am=.8, bk=.7, mx=.65, bl=.05, pf="BROKEN", ps="UNSTABLE", dv="1/16", rn=.8, te=1.0, di=.6, xf=4)
p(C4, "Skipping CD", "Loop", "Strong", "Saltos cortos sincronizados, como un CD rayado",
  am=.7, bk=.55, mx=.65, bl=0, pf="BROKEN", ps="UNSTABLE", dv="1/16", hu=0, rn=.5, ms=.25, te=.7, di=.5, xf=3)
p(C4, "Dropout", "Any", "Medium", "Huecos y caídas de nivel puntuales, como cinta con fallos",
  am=.5, bk=.6, mx=.5, pf="CUSTOM", ag=.5, pi=.3, sa=.3, te=1.0, di=.1)
p(C4, "Corrupted File", "Any", "Experimental", "Archivo corrupto: artefactos digitales muy marcados",
  am=.75, bk=.9, mx=.6, pf="BROKEN", ps="UNSTABLE", te=.9, di=1.0, rn=.8, mg=12, og=-1)
p(C4, "Stuck Needle", "Sample", "Strong", "Un fragmento corto repetido como una aguja atascada",
  am=.75, bk=.45, mx=.6, bl=0, pf="WARM", ps="UNSTABLE", dv="1/8", hu=0, rn=.05, ms=.15, sa=.5)
p(C4, "Low Battery", "Any", "Strong", "Walkman sin pilas: el pitch cae y se recupera",
  am=.55, bk=.6, mx=.6, bl=.1, pf="WARM", ps="ORGANIC", pi=.6, dd=.85, sa=.5, ag=.6)
p(C4, "Static Bloom", "Keys / pad", "Subtle", "Textura digital muy sutil de sampler antiguo",
  am=.35, bk=.35, mx=.35, bl=.3, pf="CUSTOM", ag=.35, pi=.15, sa=.25, te=.05, di=.55)
p(C4, "Fractured Kick", "Drums", "Medium", "Rompe la batería con micro-desplazamientos sincronizados",
  am=.6, bk=.45, mx=.5, bl=0, pf="BROKEN", ps="UNSTABLE", dv="1/16", hu=.15, ms=.2, te=.6, di=.25, xf=3)

C5 = "Tape & Magnetic"
p(C5, "Worn Underwear", "Any", "Medium", "Cinta gastada: saturación, agudos apagados y flutter suave",
  am=.45, bk=.55, mx=.5, bl=.2, pf="WARM", ps="ORGANIC", ag=.75, sa=.65, pi=.55, te=.25, og=-1)
p(C5, "Magnetic Dust", "Mix / bus", "Subtle", "Una capa muy fina de carácter de cinta",
  am=.2, bk=.3, mx=.2, bl=.1, pf="WARM", ag=.55, sa=.55, pi=.35, te=0, di=0, mv=2)
p(C5, "Cassette Loop", "Loop", "Medium", "Loop de casete con wow perceptible y ecos repetidos",
  am=.6, bk=.55, mx=.55, bl=.15, pf="WARM", ps="ORGANIC", pi=.75, ag=.6, sa=.5, ms=.7)
p(C5, "Reel to Reel", "Drums / bus", "Subtle", "Saturación de bobina abierta, densa y cálida, sin inestabilidad",
  am=.25, bk=.35, mx=.3, bl=.1, pf="CUSTOM", ag=.35, sa=.8, pi=0, te=0, di=0, og=-1.5)
p(C5, "Fourth Dub", "Sample", "Strong", "Copia de copia: cuatro generaciones de desgaste acumulado",
  am=.6, bk=.8, mx=.6, pf="WARM", mg=4, ag=.8, sa=.6, pi=.5, te=.35, di=.2)
p(C5, "Stretched Tape", "Keys / lead", "Strong", "Cinta estirada: wow profundo y lento",
  am=.5, bk=.65, mx=.55, bl=.2, pf="CUSTOM", ps="ORGANIC", ag=.55, pi=1.0, sa=.4, te=.15, dd=.25)
p(C5, "Tape Echo Ghost", "Vocal / lead", "Medium", "Eco de cinta en el que cada repetición está más degradada",
  am=.65, bk=.6, mx=.5, bl=.25, pf="WARM", ps="ORGANIC", sy="SYNC", dv="1/8", mg=10, ms=.4, pi=.45)
p(C5, "Answering Machine", "Vocal", "Strong", "Contestador: banda estrecha, cinta pequeña y compresión",
  am=.5, bk=.75, mx=.65, bl=0, pf="CUSTOM", ag=.95, sa=.8, pi=.5, te=.35, di=.4, lc=.9, wd=.3, og=-2)
p(C5, "Demagnetized", "Any", "Strong", "Cinta medio borrada: pierde agudos y cuerpo progresivamente",
  am=.55, bk=.85, mx=.6, pf="CUSTOM", ag=1.0, sa=.3, pi=.4, te=.3, di=.1, lc=.45, mg=10)
p(C5, "Ferric Warmth", "Bass / drums", "Subtle", "Calidez de cinta tipo I sin ningún desgaste temporal",
  am=.25, bk=.35, mx=.3, bl=.05, pf="CUSTOM", ag=.45, sa=.7, pi=0, te=0, di=0, og=-1)

C6 = "Pitch & Movement"
p(C6, "Drifting misclick", "Lead", "Subtle", "Lead con un pitch drift sutil que crece con las generaciones",
  am=.35, bk=.45, mx=.4, bl=.15, pf="CUSTOM", ps="ORGANIC", ag=.4, pi=.55, sa=.35, te=.05, di=0, mg=8)
p(C6, "Unstable Keys", "Keys", "Medium", "Wow y flutter claramente audibles en teclados",
  am=.45, bk=.6, mx=.5, bl=.2, pf="CUSTOM", ag=.45, pi=.85, sa=.35, te=.1, di=0)
p(C6, "Warped Sample", "Sample", "Strong", "Sample combado, como un vinilo alabeado",
  am=.55, bk=.7, mx=.6, bl=.15, pf="CUSTOM", ag=.55, pi=1.0, sa=.45, te=.2, dd=.4)
p(C6, "Seasick", "Pad", "Strong", "Wow amplio y lento que llega a marear",
  am=.55, bk=.8, mx=.55, bl=.5, pf="DREAMY", ps="DREAMY", pi=1.0, dd=.6, ag=.4)
p(C6, "Detuned Memories", "Any", "Medium", "Recuerdos algo desafinados respecto al original, efecto chorus",
  am=.6, bk=.5, mx=.45, bl=.3, pf="CUSTOM", ps="ORGANIC", ag=.35, pi=.7, sa=.3, te=0, di=0, mv=6, wd=1.6)
p(C6, "Flutter Pluck", "Pluck / guitar", "Subtle", "Flutter rápido pensado para plucks y guitarras punteadas",
  am=.4, bk=.4, mx=.4, bl=.1, pf="CUSTOM", ps="ORGANIC", ag=.35, pi=.6, sa=.3, te=0, di=0, ms=.3)
p(C6, "Sinking Feeling", "Any", "Medium", "Cada generación de recuerdos suena un poco más grave",
  am=.5, bk=.65, mx=.5, bl=.3, pf="CUSTOM", ag=.5, pi=.8, sa=.3, te=.1, di=0, dd=.12, mg=10)
p(C6, "Wobbly Vinyl", "Loop", "Medium", "Wow sincronizado con el tempo, como un disco descentrado",
  am=.55, bk=.55, mx=.55, bl=.15, pf="WARM", ps="ORGANIC", sy="SYNC", dv="1/4", pi=.85, ag=.6)
p(C6, "Chorus of Ghosts", "Vocal / pad", "Medium", "Varias voces fantasma, cada una con su propio drift",
  am=.7, bk=.5, mx=.5, bl=.5, pf="DREAMY", ps="DREAMY", mv=7, pi=.7, dd=.15, wd=1.8)
p(C6, "Bent Strings", "Guitar", "Subtle", "Pequeñas curvas de afinación en guitarras",
  am=.4, bk=.45, mx=.4, bl=.15, pf="CUSTOM", ps="ORGANIC", ag=.4, pi=.5, sa=.35, te=0, di=0, dd=.3)

C7 = "Chopped & Fragmented"
p(C7, "Memory Chop", "Sample", "Medium", "Chops sincronizados de recuerdos encima del original",
  am=.65, bk=.4, mx=.55, bl=.05, pf="WARM", ps="UNSTABLE", dv="1/8", hu=.1, ms=.45, xf=5)
p(C7, "Fragment Loop", "Loop", "Strong", "Fragmentos reordenados en bucle a 1/8",
  am=.8, bk=.45, mx=.65, bl=0, pf="WARM", ps="UNSTABLE", dv="1/8", hu=0, rn=.6, ms=.5, xf=4)
p(C7, "Stuttered Soul", "Vocal / sample", "Medium", "Stutters cortos para samples de soul y voces",
  am=.6, bk=.45, mx=.55, bl=.1, pf="WARM", ps="UNSTABLE", dv="1/16", hu=.05, rn=.3, ms=.3, sa=.6, xf=3)
p(C7, "Shuffle Memory", "Any", "Strong", "Fragmentos reordenados al azar, sin sincronía",
  am=.7, bk=.5, mx=.6, bl=.1, pf="BROKEN", ps="UNSTABLE", sy="FREE", rn=.9, ms=.5, te=.4, di=.2)
p(C7, "Half-Time Ghost", "Drums / loop", "Medium", "Fragmentos reproducidos a la mitad de velocidad",
  am=.55, bk=.45, mx=.5, bl=.25, pf="WARM", ps="DREAMY", pt=-12, ms=.5, ag=.6)
p(C7, "Vocal Confetti", "Vocal", "Strong", "Corta la voz en sílabas que reaparecen dispersas",
  am=.8, bk=.45, mx=.6, bl=.2, pf="CUSTOM", ps="UNSTABLE", sy="FREE", rn=.8, ms=.35, mv=6, wd=1.7, ag=.4, pi=.35, sa=.3, te=.3, di=.1)
p(C7, "Drum Memory", "Drums", "Medium", "Golpes fantasma de batería que vuelven en sync",
  am=.6, bk=.4, mx=.45, bl=.05, pf="WARM", ps="ORGANIC", dv="1/16", hu=.1, se=.75, ms=.15, xf=3)
p(C7, "Puzzle Pieces", "Sample", "Subtle", "Pocos fragmentos largos reordenados, muy musical",
  am=.35, bk=.3, mx=.45, bl=.1, pf="WARM", ps="UNSTABLE", dv="1/4", hu=.05, rn=.15, ms=.8, xf=12)
p(C7, "Rapid Recall", "Drums", "Strong", "Fragmentos muy cortos a 1/32, como un roll",
  am=.75, bk=.4, mx=.55, bl=0, pf="BROKEN", ps="UNSTABLE", dv="1/32", hu=0, rn=.2, ms=.15, xf=2, te=.3)
p(C7, "Cut-Up Diary", "Sample", "Strong", "Collage con trozos de distintas partes del loop",
  am=.75, bk=.5, mx=.6, bl=.15, pf="WARM", ps="UNSTABLE", dv="1/8", rn=.7, mm=14, ms=.4)

C8 = "Harmonic & Saturated"
p(C8, "Warm Harmonics", "Any", "Subtle", "Saturación suave que añade armónicos cálidos",
  am=.3, bk=.4, mx=.35, bl=.1, pf="CUSTOM", ag=.35, sa=.7, pi=.1, te=0, di=0, og=-1)
p(C8, "Saturated Memory", "Any", "Medium", "Los recuerdos suenan más saturados y densos que la fuente",
  am=.5, bk=.55, mx=.5, bl=.15, pf="CUSTOM", ag=.45, sa=1.0, pi=.25, te=.1, di=.05, og=-1.5)
p(C8, "Velvet Sample", "Sample", "Subtle", "Saturación y suavizado para samples duros o brillantes",
  am=.3, bk=.45, mx=.35, bl=.15, pf="WARM", ag=.75, sa=.6, pi=.1, te=0, og=-1)
p(C8, "Tube Glow", "Vocal / keys", "Subtle", "Brillo cálido de válvula para voces y teclados",
  am=.3, bk=.4, mx=.35, bl=.2, pf="CUSTOM", ps="ORGANIC", ag=.3, sa=.75, pi=.15, te=0, di=0, og=-1)
p(C8, "Thick Bass Memory", "Bass", "Medium", "Saturación con cuerpo en graves y recuerdos discretos",
  am=.35, bk=.45, mx=.4, bl=0, pf="CUSTOM", ag=.6, sa=.85, pi=0, te=0, di=0, wd=0, ms=.4, og=-1.5)
p(C8, "Burnt Sugar", "Lead / keys", "Strong", "Saturación fuerte pero musical, dulce y rota",
  am=.55, bk=.8, mx=.55, bl=.15, pf="CUSTOM", ag=.5, sa=1.0, pi=.35, te=.25, di=.2, og=-2)
p(C8, "Console Color", "Mix", "Subtle", "Carácter de mesa de mezclas para el bus",
  am=.15, bk=.3, mx=.2, bl=.05, pf="CUSTOM", ag=.3, sa=.65, pi=0, te=0, di=0, mv=2, og=-0.5)
p(C8, "Harmonic Shadows", "Pad / keys", "Medium", "Recuerdos con variación armónica que acompañan a la fuente",
  am=.55, bk=.5, mx=.45, bl=.4, pf="DREAMY", sa=.8, pi=.5, mg=8)
p(C8, "Amber Drive", "Guitar", "Medium", "Saturación magnética con algo de drive para guitarras",
  am=.4, bk=.55, mx=.45, bl=.15, pf="WARM", ps="ORGANIC", ag=.55, sa=.9, pi=.3, og=-1.5)
p(C8, "Honey Drums", "Drums", "Medium", "Batería redondeada y saturada",
  am=.4, bk=.5, mx=.45, bl=.1, pf="WARM", ag=.7, sa=.85, pi=.05, te=.1, ms=.25, og=-1.5)

C9 = "Experimental & Creative"
p(C9, "Memory Mutation", "Any", "Experimental", "Colisiones Mutation que convierten los recuerdos en algo nuevo",
  am=.75, bk=.6, mx=.6, bl=.35, co=True, cm="MUTATION", ca=.7, cp=.7, mu=.7, mv=6)
p(C9, "Time Collapse", "Loop", "Experimental", "Muchas generaciones y colisiones granulares: el tiempo se derrumba",
  am=.85, bk=.8, mx=.65, bl=.4, pf="BROKEN", ps="UNSTABLE", co=True, cm="GRANULAR", ca=.7, cp=.6, mg=12, mm=14)
p(C9, "Recursive Dreams", "Pad / vocal", "Experimental", "Las colisiones se guardan como recuerdos que generan otros nuevos",
  am=.75, bk=.6, mx=.6, bl=.7, pf="DREAMY", ps="DREAMY", co=True, cm="BLEND", ca=.6, cp=.6, sc=True, mg=12, mm=14)
p(C9, "Granular Garden", "Any", "Experimental", "Colisiones granulares constantes, textura de partículas",
  am=.9, bk=.5, mx=.6, bl=.5, pf="DREAMY", ps="UNSTABLE", co=True, cm="GRANULAR", ca=.8, cp=.9, mv=8, wd=1.7)
p(C9, "Fever Dream", "Any", "Experimental", "Personalidades DREAMY y UNSTABLE llevadas al límite",
  am=.9, bk=.85, mx=.65, bl=.75, pf="DREAMY", ps="UNSTABLE", rn=.9, pi=1.0, dd=.5, mv=8)
p(C9, "Lost Signal", "Any", "Experimental", "Corrupción y cortes extremos, como una transmisión perdida",
  am=.8, bk=.95, mx=.65, bl=.2, pf="BROKEN", ps="UNSTABLE", te=1.0, di=1.0, lc=.6, rn=.8, og=-1.5)
p(C9, "Ouroboros", "Loop", "Experimental", "El recuerdo se alimenta de sí mismo hasta el máximo de generaciones",
  am=.8, bk=.75, mx=.6, bl=.3, pf="WARM", mg=12, mm=16, rn=.2, ms=.6)
p(C9, "Alien Choir", "Vocal", "Experimental", "Mutación de afinación sobre voces, coro irreal",
  am=.8, bk=.6, mx=.6, bl=.65, pf="DREAMY", ps="DREAMY", co=True, cm="MUTATION", ca=.6, cp=.8, mu=1.0, mv=7, wd=1.8)
p(C9, "Frozen Moment", "Any", "Experimental", "Pensado para usar con FREEZE: congela un instante y lo hace evolucionar",
  am=.7, bk=.7, mx=.6, bl=.55, pf="DREAMY", mg=12, mm=10, rn=.6, co=True, cm="BLEND", cp=.4)
p(C9, "Entropy", "Any", "Experimental", "Todos los motores al máximo que permiten los límites",
  am=1.0, bk=1.0, mx=.7, bl=.8, pf="BROKEN", ps="UNSTABLE", co=True, cm="MUTATION", ca=1.0, cp=1.0, mu=1.0,
  sc=True, mg=12, mm=16, mv=8, rn=1.0, ag=1.0, pi=1.0, sa=1.0, te=1.0, di=1.0, og=-2)

C10 = "Instrument & Source"
p(C10, "Ghost Rhodes", "Rhodes", "Medium", "Rhodes con notas fantasma y ondulación de cinta",
  am=.55, bk=.45, mx=.5, bl=.4, pf="WARM", ps="DREAMY", pi=.6, ag=.6, ms=.6)
p(C10, "Forgotten Vocal", "Vocal", "Medium", "Voz con eco de cinta envejecido y fantasmas suaves",
  am=.5, bk=.5, mx=.45, bl=.35, pf="WARM", ps="ORGANIC", dv="1/8", ag=.7, pi=.4, lc=.15, ms=.55)
p(C10, "Dusty Drums", "Drums", "Medium", "Batería polvorienta: saturación y agudos apagados",
  am=.4, bk=.6, mx=.45, bl=.1, pf="WARM", ag=.8, sa=.7, pi=.05, te=.2, di=.3, ms=.2, og=-1)
p(C10, "Lo-Fi Guitar", "Guitar", "Medium", "Guitarra con flutter y calidez de casete",
  am=.45, bk=.55, mx=.45, bl=.2, pf="WARM", ps="ORGANIC", pi=.65, ag=.65, sa=.55, di=.15)
p(C10, "Vintage Sub", "Bass", "Subtle", "Graves cálidos sin tocar la afinación, para no desafinar el bajo",
  am=.25, bk=.4, mx=.3, bl=0, pf="CUSTOM", ag=.55, sa=.65, pi=0, te=0, di=0, wd=0, og=-1)
p(C10, "Old Hollywood Strings", "Strings", "Medium", "Cuerdas con el brillo apagado de una película antigua",
  am=.45, bk=.55, mx=.45, bl=.45, pf="WARM", ps="DREAMY", ag=.8, pi=.45, sa=.45, lc=.25)
p(C10, "Choir Memory", "Choir", "Medium", "Coros y voces apiladas con capas atmosféricas",
  am=.6, bk=.45, mx=.5, bl=.65, pf="DREAMY", ps="DREAMY", mv=6, ms=.75, wd=1.5)
p(C10, "Smoky Horns", "Horns", "Medium", "Vientos con saturación de cinta y algo de eco",
  am=.45, bk=.5, mx=.45, bl=.25, pf="WARM", ps="ORGANIC", sa=.75, ag=.6, pi=.3, og=-1)
p(C10, "Bell Memories", "Bells / mallets", "Subtle", "Campanas y mallets con ecos frágiles",
  am=.5, bk=.35, mx=.4, bl=.45, pf="DREAMY", ps="ORGANIC", ag=.4, pi=.35, ms=.6)
p(C10, "Polaroid Synth", "Synth", "Medium", "Sintes digitales convertidos en algo analógico y gastado",
  am=.45, bk=.55, mx=.45, bl=.25, pf="WARM", ag=.7, sa=.6, pi=.55, te=.15, di=.1)

assert len(P) == 100, len(P)
names = [x["name"] for x in P]
assert len(set(names)) == 100, "duplicate names"

out = dict(format="throwback-factory-presets", version=1, presets=P)
here = os.path.dirname(os.path.abspath(__file__))
path = os.path.join(here, "..", "Resources", "factory_presets.json")
with open(path, "w", encoding="utf-8") as f:
    json.dump(out, f, ensure_ascii=False, indent=1)
print("wrote", len(P), "presets to", os.path.normpath(path))
