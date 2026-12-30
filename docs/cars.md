# Cars

A personal collection, picked for how differently they drive. Handling notes are targets for the game, exaggerated on purpose, not measurements.

## The nine in the game (Sean's choice, 29 December)

Length and wheelbase have to be right, because the look and the handling need to match. Sizes in metres, from published
figures (sources below); where they disagreed, the likeliest. Outlines and overhangs are by eye (`art/cars/NAME/car.json`, which the car tool edits).

| Car | Length | Width | Height | Wheelbase | How it should drive |
|---|---|---|---|---|---|
| Lancia 037 | 3.915 | 1.85 | 1.245 | 2.44 | Mid-engined, rear-drive, supercharged so no lag. Sharp, steered on the throttle, spins if you lift off mid-slide |
| Audi Sport Quattro S1 | 4.24 | 1.86 | 1.344 | 2.204 | AWD, turbo. Long body on the shortest wheelbase: eager, nervous, a big shove when the boost comes. Replaced the long Quattro: Sean prefers the shorter look |
| MG Metro 6R4 | 3.657 | 1.87 | 1.50 | 2.391 | Mid-engined, AWD, no turbo. Changes direction fastest, twitchy, tall enough to roll easily |
| Renault 5 Turbo | 3.664 | 1.752 | 1.323 | 2.43 | Mid-engined, rear-drive, turbo. A go-kart with lag |
| Ford Escort RS2000 (Mk2 assumed) | 4.14 | 1.595 | 1.385 | 2.405 | Rear-drive, modest power. Long easy slides |
| BMW E30 M3 | 4.345 | 1.68 | 1.37 | 2.565 | Rear-drive, revvy. Tidy and precise; brilliant on tarmac, outgunned on gravel |
| Mercedes 190E 2.3-16 | 4.43 | 1.706 | 1.361 | 2.665 | Rear-drive. The long car: calm, lazy slides, needs setting up early |
| Toyota Celica GT-Four ST185 | 4.42 | 1.745 | 1.305 | 2.525 | AWD, turbo. The forgiving all-rounder; nearly the numbers Sean first liked |
| Saab 99 Turbo | 4.45 | 1.69 | 1.435 | 2.473 | The only front-drive one, turbo. Power runs wide, lifting off tucks it in |

The numbers are `cars` in `sub.c`; `tools/drive_test.sh` ends with a comparison. TARM and SNOW are
its grip on tarmac and on snow or mud (GRIP is gravel), and PULL how much of its push gets to the ground on snow: four-wheel
drive nearly all. `rival_pace` slows or speeds the rivals for each car and surface, so any car can win. Not done yet: separate bodies in more detail than an outline.

## Joke car

- Mercedes 280E (W123): the big taxi. A pair finished first and second in the 1977 London to Sydney. Slow, soft, unbreakable.

## Others that came up

- Rear-drive: Opel Manta 400, Nissan 240RS, Talbot Sunbeam Lotus (hatch), Celica Twincam Turbo TA64
- AWD: Peugeot 205 T16 (hatch), Lancia Delta S4, Ford RS200
- Later era: Lancia Delta Integrale, Mazda 323 4WD, Sierra Cosworth, Escort Cosworth

The BMW 325iX was real, but no works rally programme turned up.

## Sources

- Sizes: [037](https://auto-data.net/en/lancia-rally-037-stradale-2.0-205hp-47179), [S1](https://www.motor-car.net/audi/item/10804-quattro-s1-e2-1984-86), [R5 Turbo](https://www.wikiwand.com/en/Renault_5_Turbo), [RS2000](https://www.whichcar.com.au/specs/1980-ford-escort-rs-2000-petrol-2d-sedan-mYf3XJH7Af), [M3](https://www.vehiclesizes.com/cars/bmw/m3/m3-coupe-e30-1986), [190E](https://auto-data.net/en/mercedes-benz-190-w201-e-2.3-16-177hp-12813), [ST185](https://handwiki.org/wiki/Engineering:Toyota_Celica_GT-Four), [Saab 99](https://en.wikipedia.com/wiki/Saab_99)

- 6R4 dimensions: https://www.ultimatecarpage.com//spec/8076/MG-Metro-6R4.html
- Short Quattro: https://www.classicandsportscar.com/node/53317
- E30 M3 in Corsica: https://www.supercars.net/blog/1986-bmw-m3-e30/
- 190E rally plans: https://zephr.autocar.co.uk/node/128432
- 280E in 1977: https://club.shannons.com.au/club/news/mercedes-benz-280e-london-to-sydney-efficiency-with-a-capital-e
