; mkgmap: --code-page=1252 --lower-case
; A line, a polygon and points around 175°; make_fixtures.py also writes the map moved 5° east, across 180°.
[IMG ID]
CodePage=1252
LblCoding=9
ID=63570014
Name=QMS antimeridian
Levels=2
Level0=24
Level1=18
Zoom0=0
Zoom1=1
[END-IMG ID]

[POI]
Type=0x2A00
Data0=(-16.9000000,174.9000000)
Label=West Point
[END]

[POI]
Type=0x2A00
Data0=(-16.9000000,175.1000000)
Label=East Point
[END]

[POLYLINE]
Type=0x02
Data0=(-17.0000000,174.8000000), (-16.9500000,174.9500000), (-17.0500000,175.0500000), (-17.0000000,175.2000000)
Label=Date Line Road
[END]

[POLYGON]
Type=0x3C
Data0=(-17.3000000,174.7000000), (-17.3000000,175.3000000), (-17.1000000,175.3000000), (-17.1000000,174.7000000), (-17.3000000,174.7000000)
Label=Date Line Lake
[END]
