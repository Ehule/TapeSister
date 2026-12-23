/* Inventory of the supplied ppooll 9.0.3 acts and v9 contributions.
   Persistent project and favorite IDs. Never renumber or reuse a row.
   An unimplemented act is informational and cannot produce a card. */
static const TsAct acts[TS_ACT_COUNT+1]={
    [1]={"2Dsliders","Drag a surface for X and Y plus both inversions. Assign each lane to a parameter.",TS_MATRIX_FX_MODULATOR},
    [2]={"_act_overview","Double-click to browse all 177 acts, filter by family and insert a card.",TS_MATRIX_FX_UTILITY},
    [3]={"amxd@",NULL,0},
    [4]={"analyze@","Monitor the loudest bin, spectral centroid and flatness. Audio passes unchanged.",TS_MATRIX_FX_SPECTRA,
        {"GAIN","SMOOTH","LOW","HIGH","CONTRAST","CHANNEL"},{40,53,0,96,49,50,100}},
    [5]={"animator@","Four moving band levels. Sweep the phase spacing or offset the right channel.",TS_MATRIX_FX_SCULPT,
        {"LOW EDGE","RANGE","DEPTH","RATE","PHASE","STEREO"},{23,66,78,21,37,62,100}},
    [6]={"arpanner","Stereo auto pan / motion rate and depth.",TS_MATRIX_FX_AUTOPAN},
    [7]={"autocount@","Stepped counters. Choose a mapped range and edit the curve to change the steps.",TS_MATRIX_FX_MODULATOR},
    [8]={"bandfollower","Four independent band envelopes / connect a key and map the lanes.",TS_MATRIX_FX_MODULATOR},
    [9]={"banger","Stagger four tempo triggers. Shift a lane in Rhythm to change its delay.",TS_MATRIX_FX_MODULATOR},
    [10]={"beast","Rewriting oscillator / seed it from a tile or a cable.",TS_MATRIX_FX_BEAST},
    [11]={"beauty","Four coupled delays / tune each return separately.",TS_MATRIX_FX_BEAUTY},
    [12]={"benjolino","Two oscillators clock a shift register through a resonant low-pass filter.",TS_MATRIX_FX_SOURCE,
        {"OSC A","OSC B","RUNGLER","CUTOFF","RESONANCE","FEEDBACK"},{31,18,53,58,45,31,100}},
    [13]={"bildsynthi","Filter with the active Spectral image. Open Spectral to load a picture and scan it.",TS_MATRIX_FX_SPECTRA,
        {"POSITION","RANGE","THRESHOLD","SMOOTH","INVERT","DEPTH"},{50,50,12,46,0,91,100}},
    [14]={"brown","Brownian noise / clock, step size and DC rejection.",TS_MATRIX_FX_BROWN},
    [15]={"buffer_host","Living Buffer / shared rolling tape. Add independent readers.",TS_MATRIX_FX_BUFFER},
    [16]={"buffub","Overdub live input onto a private copy of a region. Write at zero protects the recording.",TS_MATRIX_FX_READER,
        {"START","LENGTH","WRITE","INPUT","SPEED","RETURN"},{0,57,51,61,50,88,100}},
    [17]={"chaos","Lorenz attractor / three related modulation paths.",TS_MATRIX_FX_MODULATOR},
    [18]={"chebyshev@","Harmonic waveshaper / blend neighboring polynomial orders.",TS_MATRIX_FX_CHEBY},
    [19]={"chorus@","Stereo modulated delay / rate, depth and feedback.",TS_MATRIX_FX_CHORUS},
    [20]={"cll_cltl@","A moving dot sweeps a spectral window. Degrade steps the signal ahead of the FFT.",TS_MATRIX_FX_SPECTRA,
        {"X","Y","FREQUENCY","SPREAD","DEGRADE","DEPTH"},{43,64,47,28,21,72,100}},
    [21]={"clocker@","Four elapsed-time ramps, starting together on transport Home. Draw events along them.",TS_MATRIX_FX_MODULATOR},
    [22]={"cloud","Eight moving sine voices wander between stereo pitch and amplitude distributions.",TS_MATRIX_FX_SOURCE,
        {"ROOT","RANGE","MOTION","SPREAD","THIN","MORPH"},{29,54,24,83,30,54,100}},
    [23]={"control@","Four assignable manual controls. Use the knob reader to link one parameter to another.",TS_MATRIX_FX_MODULATOR},
    [24]={"delayloops","Three panned delay lines. Push one feedback fully up to close its input and loop.",TS_MATRIX_FX_ROOM,
        {"TIME 1","TIME 2","TIME 3","FEEDBACK 1","FEEDBACK 2","FEEDBACK 3"},{28,47,68,49,55,62,70}},
    [25]={"demosound@","Calibration source. Choose sine, triangle, pink noise, white noise or a click train.",TS_MATRIX_FX_SOURCE,
        {"PITCH","SIGNAL","LEVEL","RATE","DECAY","PAN"},{48,0,46,32,45,50,100}},
    [26]={"distort@","Bit reduction, sample hold and hard clipping.",TS_MATRIX_FX_DEGRADE},
    [27]={"envM","A bank of one-shot envelopes. Key edges and hits retrigger separate pairs.",TS_MATRIX_FX_MODULATOR},
    [28]={"eq@","Editable stereo EQ / open the equalizer for band controls.",TS_MATRIX_FX_EQ},
    [29]={"equalAmp","Match eight bands of input A to the amplitudes in B. Floor protects quiet bands.",TS_MATRIX_FX_PAIRED,
        {"STRENGTH","FLOOR","SMOOTH","MAG A","MAG B","CEILING"},{73,32,36,65,64,56,100}},
    [30]={"euclid","Four Euclidean pulse lanes. Preview drives a filter.",TS_MATRIX_FX_MODULATOR},
    [31]={"feedbacker","A level follower drives a filtered feedback loop. Return pushes it toward a howl.",TS_MATRIX_FX_SCULPT,
        {"BREAKPOINT","THRESHOLD","AVERAGE","RETURN","CUTOFF","RESONANCE"},{49,22,37,55,63,54,90}},
    [32]={"fffb@","Eight parallel band-pass filters with variable spacing, alternating pan and gain.",TS_MATRIX_FX_SCULPT,
        {"ROOT","INTERVAL","Q","TILT","PAN","RIPPLE"},{28,60,66,50,71,24,100}},
    [33]={"flop","Loop or trigger a tile, a Living Buffer or live input. Double-click to edit the region.",TS_MATRIX_FX_FLOP},
    [34]={"fmrm","FM carrier and modulator. Raise Ring to multiply the incoming sound.",TS_MATRIX_FX_SOURCE,
        {"CARRIER","HARMONICITY","INDEX","RING","FINE","STEREO"},{42,24,38,0,50,22,100}},
    [35]={"forbiddenP","Shift, invert and hold the peaks of a spectral mask. Noise can excite the filter.",TS_MATRIX_FX_SPECTRA,
        {"SHIFT","FLIP","BOOST","PEAKS","FADE","NOISE"},{51,0,68,36,67,0,100}},
    [36]={"frack","X/Y gesture lanes / open Surface to play and record.",TS_MATRIX_FX_MODULATOR},
    [37]={"freeverb@","Eight damped combs and four diffusers per side. Raise Freeze past halfway to hold.",TS_MATRIX_FX_ROOM,
        {"ROOM","DAMPING","WIDTH","FREEZE","DIFFUSE","LEVEL"},{63,37,94,0,66,54,54}},
    [38]={"frequenzteiler","Four saw subharmonics. External follows positive input crossings.",TS_MATRIX_FX_SOURCE,
        {"ROOT","DIVIDE","SPREAD","SLOPE","EXTERNAL","WIDTH"},{54,0,32,53,0,58,100}},
    [39]={"gamepad@",NULL,0},
    [40]={"gg.rainer","Grain cloud / single pitch, dense overlapping grains.",TS_MATRIX_FX_CHORD_GRAIN},
    [41]={"gizmo@","Shift spectral peaks in pitch. Detune the stereo channels or add slow pitch drift.",TS_MATRIX_FX_SPECTRA,
        {"SEMITONES","FINE","SPREAD","RANDOM","LOW CUT","HIGH CUT"},{61,50,8,0,0,94,100}},
    [42]={"gverb@","A four-line stereo room with early reflections and adjustable predelay.",TS_MATRIX_FX_ROOM,
        {"DECAY","SIZE","ABSORB","WIDTH","EARLY","PREDELAY"},{74,54,41,80,32,15,55}},
    [43]={"hardplay","Play a region forward or backward. Shuffle jumps between chunks on the next wrap.",TS_MATRIX_FX_READER,
        {"START","LENGTH","SPEED","SHUFFLE","CHUNK","FADE"},{0,100,75,0,34,13,100}},
    [44]={"INmulti",NULL,0},
    [45]={"jit.2oscbank",NULL,0},
    [46]={"jit.3m@",NULL,0},
    [47]={"jit.blobs",NULL,0},
    [48]={"jit.brcosa@",NULL,0},
    [49]={"jit.buf",NULL,0},
    [50]={"jit.buffer@",NULL,0},
    [51]={"jit.copyprot.act",NULL,0},
    [52]={"jit.display@",NULL,0},
    [53]={"jit.grab@",NULL,0},
    [54]={"jit.lcd@",NULL,0},
    [55]={"jit.op@",NULL,0},
    [56]={"jit.player",NULL,0},
    [57]={"jit.slide@",NULL,0},
    [58]={"jit.videoplanes",NULL,0},
    [59]={"jit.videoplanesP",NULL,0},
    [60]={"jit.world@",NULL,0},
    [61]={"kaos@","A gesture pad with correlated X and Y motion. Draw a new path or take over by hand.",TS_MATRIX_FX_MODULATOR},
    [62]={"karma@","Loop and overdub the live input. A loaded sample is a read-only starting layer.",TS_MATRIX_FX_READER,
        {"START","LENGTH","SPEED","OVERDUB","FEEDBACK","REVERSE"},{0,76,50,65,78,0,100}},
    [63]={"kk.rainer","Grain cloud / scattered octaves and variable position.",TS_MATRIX_FX_CHORD_GRAIN},
    [64]={"kompressor","Stereo compressor with sidechain and editable dynamics.",TS_MATRIX_FX_COMPRESSOR},
    [65]={"LFFO","Shaped oscillator with smooth drift and clipping. External multiplies a cable.",TS_MATRIX_FX_SOURCE,
        {"PITCH","SHAPE","CLIP","RANDOM","EXTERNAL","PHASE"},{28,26,22,18,0,12,100}},
    [66]={"limi","Stereo peak limiter / threshold, release and makeup.",TS_MATRIX_FX_LIMI},
    [67]={"link@",NULL,0},
    [68]={"matriarch@","Position two independent stereo pairs with separate width and output gain.",TS_MATRIX_FX_PAIRED,
        {"PAN A","PAN B","WIDTH A","WIDTH B","LEVEL A","LEVEL B"},{27,73,81,81,71,71,100}},
    [69]={"matrix@","A stereo output matrix. Route the two mono sums independently and flip polarity.",TS_MATRIX_FX_PAIRED,
        {"A TO L","A TO R","B TO L","B TO R","INVERT A","INVERT B"},{91,18,16,90,0,0,100}},
    [70]={"mc.mod","Stereo oscillator with phase tilt, per-cycle jitter and folding. Raise Ring for AM.",TS_MATRIX_FX_SOURCE,
        {"PITCH","FOLD","TILT","JITTER","RING","PHASE"},{20,27,54,11,0,43,100}},
    [71]={"mc.random@","Eight stepped random control lanes. Reseed a lane with Hold in Rhythm.",TS_MATRIX_FX_MODULATOR},
    [72]={"mcpanner","Pan input channels independently to new random positions with adjustable glide.",TS_MATRIX_FX_PAIRED,
        {"CENTRE","RATE","SLIDE","RANGE","WIDTH","B LEVEL"},{50,43,52,94,62,64,100}},
    [73]={"midikeys",NULL,0},
    [74]={"mixer@","Two stereo faders, balance per pair and a link between faders.",TS_MATRIX_FX_PAIRED,
        {"LEVEL A","LEVEL B","PAN A","PAN B","LINK","MASTER"},{76,60,37,64,0,72,100}},
    [75]={"modul.ator","Draw a looping curve and map its range to another card.",TS_MATRIX_FX_MODULATOR},
    [76]={"morph","Two spectral inputs / hold either side and blend.",TS_MATRIX_FX_MORPH},
    [77]={"mubugrain@","Scatter overlapping grains around a position and soften them through a low-pass.",TS_MATRIX_FX_READER,
        {"POSITION","SIZE","PITCH SHIFT","DENSITY","CUTOFF","SCATTER"},{35,41,54,62,67,38,100}},
    [78]={"multitap","Eight taps. Spread the echoes unevenly or freeze the feedback loop.",TS_MATRIX_FX_ROOM,
        {"TIME","SPACING","RETURN","DAMPING","WIDTH","FREEZE"},{54,47,42,53,85,0,65}},
    [79]={"munger@","Randomize grain lengths, positions and stereo placement with independent voices.",TS_MATRIX_FX_READER,
        {"SIZE","VARIATION","PITCH SHIFT","SCATTER","DENSITY","PAN"},{28,57,43,88,48,82,100}},
    [80]={"nodes@","Move between four corner nodes. Each lane carries the weight of one corner.",TS_MATRIX_FX_MODULATOR},
    [81]={"noize@","Interpolated noise / clock, cutoff and resonance.",TS_MATRIX_FX_NOIZE},
    [82]={"normalize","Lift quiet sounds toward Breakpoint. Threshold limits the boost near silence.",TS_MATRIX_FX_SCULPT,
        {"BREAKPOINT","THRESHOLD","AVERAGE","RISE","FALL","LINK"},{54,20,34,26,46,100,100}},
    [83]={"notepad@","Double-click to write a short patch note. The first line appears on the card.",TS_MATRIX_FX_UTILITY},
    [84]={"op@","Add, subtract, multiply, divide, minimum, maximum or difference. Rescale and clip.",TS_MATRIX_FX_PAIRED,
        {"OPERATION","SCALE A","SCALE B","BIAS","SYMMETRY","CLIP"},{0,50,50,50,50,56,100}},
    [85]={"oscbank@","Eight weighted partials with variable harmonic stretch and frequency scatter.",TS_MATRIX_FX_SOURCE,
        {"ROOT","STRETCH","TILT","ODD","SPREAD","NOISE"},{30,50,41,56,50,5,100}},
    [86]={"overdrive@","Soft drive with asymmetry and a tone filter.",TS_MATRIX_FX_DRIVE},
    [87]={"paf@","Phase-aligned formant synthesis with variable bandwidth and vibrato.",TS_MATRIX_FX_SOURCE,
        {"PITCH","FORMANT","BANDWIDTH","VIBRATO","SPEED","WIDTH"},{32,51,28,14,26,17,100}},
    [88]={"peakfinder","Detect peaks on the left or from B. Gate or duck the delayed stereo signal.",TS_MATRIX_FX_PAIRED,
        {"THRESHOLD","ATTACK","DECAY","INVERT","LOOKAHEAD","B KEY"},{18,23,48,0,61,0,100}},
    [89]={"peakfollow@","Map the level of the sidechain to controls with adjustable rise and decay.",TS_MATRIX_FX_MODULATOR},
    [90]={"period","Four different repeating periods, locked to tempo. Edit each rhythm independently.",TS_MATRIX_FX_MODULATOR},
    [91]={"pHARM4@","Four overlapping pitch shifters. Center is unison. The outer limits are two octaves.",TS_MATRIX_FX_READER,
        {"VOICE 1","VOICE 2","VOICE 3","VOICE 4","WINDOW","SPREAD"},{25,50,65,79,36,72,100}},
    [92]={"pr.6groov","Sequence up to six slices. Shuffle selects a new slice on a clock edge.",TS_MATRIX_FX_READER,
        {"START","LENGTH","SPEED","RATE","SLICES","SHUFFLE"},{0,88,74,43,100,23,100}},
    [93]={"pr.spectfreeze","Capture one advancing spectrum. Scan earlier frames or clock the captures with Rate.",TS_MATRIX_FX_SPECTRA,
        {"FREEZE","SLIDE","DENOISE","SCAN","RATE","FADE"},{0,61,6,0,0,87,100}},
    [94]={"pr.spectplay","Record a moving spectral loop. Stop Record and scrub the rate forward or backward.",TS_MATRIX_FX_SPECTRA,
        {"RECORD","WINDOW","SPEED","LOW","MID","HIGH"},{100,77,75,55,50,47,100}},
    [95]={"prdelay@","Independent left and right delays with crossed feedback.",TS_MATRIX_FX_PRDELAY},
    [96]={"pulse@","Tempo pulse lanes with different periods.",TS_MATRIX_FX_MODULATOR},
    [97]={"pulsegen","Trigger a decaying resonant impulse. Set Rate to zero for manual strikes.",TS_MATRIX_FX_SOURCE,
        {"PITCH","RATE","DECAY","SMOOTH","FORMANT","SPACE"},{47,48,50,22,33,18,100}},
    [98]={"quant","Quantize bipolar signals into 1 to 25 steps per octave. Hold on a clock or B edges.",TS_MATRIX_FX_PAIRED,
        {"DIVISIONS","RANGE","ROOT SHIFT","GLIDE","RATE","KEY GATE"},{46,52,50,11,0,0,100}},
    [99]={"random0_1-","Seeded sequences of zeros and ones. Use as switches or map them to two values.",TS_MATRIX_FX_MODULATOR},
    [100]={"random@","Stepped sample and hold / four independent patterns.",TS_MATRIX_FX_MODULATOR},
    [101]={"rec@","Capture up to 60 seconds. Press Stop and then Keep to transfer the take to a tile.",TS_MATRIX_FX_BUFFER},
    [102]={"rec_events","Record a gesture, keep its timing and loop the resulting editable control lanes.",TS_MATRIX_FX_MODULATOR},
    [103]={"rez@","Eight tuned resonators. Scatter moves individual partials away from the harmonic series.",TS_MATRIX_FX_SCULPT,
        {"ROOT","STRETCH","DECAY","TILT","SPREAD","SCATTER"},{36,52,77,43,64,17,100}},
    [104]={"rm@","Ring mod / internal oscillator or external carrier on B.",TS_MATRIX_FX_RING},
    [105]={"scope@","Watch the waveform without changing the audio. Trigger locks on rising zero crossings.",TS_MATRIX_FX_SPECTRA,
        {"ZOOM","TIME","CHANNEL","OFFSET","TRIGGER","PERSIST"},{36,33,50,50,0,0,100}},
    [106]={"SDIFter",NULL,0},
    [107]={"selector@","Select A or B for each side. Turn Link down to switch them independently.",TS_MATRIX_FX_PAIRED,
        {"LEFT","RIGHT","RAMP","LEVEL A","LEVEL B","LINK"},{0,0,18,100,100,100,100}},
    [108]={"signaltocontrol","Convert key edges into a pulse, decay, ramp and held level for mapped controls.",TS_MATRIX_FX_MODULATOR},
    [109]={"simproov","Four simultaneous loops with independent levels. Load a bank or split one sample.",TS_MATRIX_FX_READER,
        {"LOOP 1","LOOP 2","LOOP 3","LOOP 4","SPEED","DETUNE"},{80,58,46,35,50,13,100}},
    [110]={"sinsE","Staggered sine envelopes. Strike to restart all partials.",TS_MATRIX_FX_SOURCE,
        {"ROOT","COUNT","RATE","ATTACK","RELEASE","PAN"},{32,63,38,19,69,53,100}},
    [111]={"sinus","Stereo sine pair with an adjustable octave grid, fine tuning and tremolo.",TS_MATRIX_FX_SOURCE,
        {"PITCH","DIVISIONS","RELATIVE","FINE","SPREAD","TREMOLO"},{35,32,50,50,13,0,100}},
    [112]={"snap@","Store up to four snapshots of mapped controls. Move the surface to recall or blend.",TS_MATRIX_FX_MODULATOR},
    [113]={"sonogram@","Scroll through the last 208 spectra. Blend linear and logarithmic frequency scales.",TS_MATRIX_FX_SPECTRA,
        {"GAIN","LOG FREQ","LOW","HIGH","SCROLL","CONTRAST"},{46,84,0,98,47,49,100}},
    [114]={"spat.abba@","Convert A-format, AmbiX and FuMa in pairs. Use two identically set cards for four outputs.",TS_MATRIX_FX_FIELD,
        {"FORMAT","PAIR","GAIN A","GAIN B","TRIM","SWAP"},{0,0,50,50,50,0,100}},
    [115]={"spat.ambicontrol@","An editable four-lane orbit. Map to azimuth, elevation, distance and source width.",TS_MATRIX_FX_MODULATOR},
    [116]={"spat.ambidecode@","Decode first-order AmbiX to two virtual speakers. Connect W Y to A and Z X to B.",TS_MATRIX_FX_FIELD,
        {"ANGLE","TILT","FOCUS","WIDTH","CENTRE","GAIN"},{33,50,62,85,50,50,100}},
    [117]={"spat.ambiencode@","Encode the stereo input. Use two copies with Pair low and high for W Y and Z X.",TS_MATRIX_FX_FIELD,
        {"AZIMUTH","ELEVATION","DISTANCE","WIDTH","PAIR","GAIN"},{50,50,25,0,0,50,100}},
    [118]={"spat.ambimonitor@","Monitor the soundfield on a compass and listen to a stereo decode. A is W Y, B is Z X.",TS_MATRIX_FX_FIELD,
        {"SMOOTH","ZOOM","ROTATION","FOCUS","WIDTH","GAIN"},{46,46,50,50,94,50,100}},
    [119]={"spat.ambipanning@","Encode and decode a stereo source in one pass. Map Azimuth to an orbit.",TS_MATRIX_FX_FIELD,
        {"AZIMUTH","ELEVATION","DISTANCE","WIDTH","ANGLE","FOCUS"},{39,50,21,37,54,69,100}},
    [120]={"spat.ambitransform@","Rotate, tilt or reflect an AmbiX field. Pair selects W Y or Z X.",TS_MATRIX_FX_FIELD,
        {"ROTATE","TILT","FLIP X","FLIP Y","FLIP Z","PAIR"},{50,50,0,0,0,0,100}},
    [121]={"spat.uhj2b@","Experimental horizontal UHJ decode to AmbiX pairs with a short Hilbert filter.",TS_MATRIX_FX_FIELD,
        {"WIDTH","DEPTH","GAIN W","GAIN X","GAIN Y","PAIR"},{50,50,50,50,50,0,100}},
    [122]={"spectral_sins","Partial Choir / eight resonating bands with tuning and decay.",TS_MATRIX_FX_PARTIALS},
    [123]={"svf2@","State-variable filter / low, band, high and notch.",TS_MATRIX_FX_SVF},
    [124]={"tetris@",NULL,0},
    [125]={"TFF","Four harmonic resonances with independent band levels and a common tuning.",TS_MATRIX_FX_SCULPT,
        {"ROOT","Q","BAND 1","BAND 2","BAND 3","BAND 4"},{46,72,77,59,41,70,100}},
    [126]={"threekomp","Three linked stereo compressors with separate thresholds below 200 Hz and above 2 kHz.",TS_MATRIX_FX_SCULPT,
        {"LOW THR","MID THR","HIGH THR","RATIO","RELEASE","MAKEUP"},{55,49,45,63,48,26,100}},
    [127]={"timeline@","Draw four long breakpoint lanes. Each lane loops over a different timeline.",TS_MATRIX_FX_MODULATOR},
    [128]={"trackpad_faders@","Use the four on-screen faders on the surface with a mouse or trackpad.",TS_MATRIX_FX_MODULATOR},
    [129]={"transientshaper","Transient processor / reshape the attack and body.",TS_SISTER_FX_TRANSIENT},
    [130]={"TSSSF","Play 25 keys. Blend equal and just ratios, then filter the saw and pulse oscillators.",TS_MATRIX_FX_SOURCE,
        {"ROOT","KEY","TUNING","CUTOFF","RESONANCE","DECAY"},{32,50,87,68,48,72,100}},
    [131]={"vbap@","Pan two sources across a stereo speaker pair with rotation and bounce.",TS_MATRIX_FX_PAIRED,
        {"ANGLE","SPREAD","ROTATE","BOUNCE","APERTURE","B LEVEL"},{39,35,24,33,70,62,100}},
    [132]={"vst@",NULL,0},
    [133]={"w_filter","Cascade up to four low, band, bell, notch or high filters. Gain centers at unity.",TS_MATRIX_FX_SCULPT,
        {"CUTOFF","Q","GAIN","TYPE","DEPTH","STAGES"},{65,40,70,54,85,8,100}},
    [134]={"walk","Four seeded step walks. Preview drives a filter.",TS_MATRIX_FX_MODULATOR},
    [135]={"wavelets","Windowed wave trains with a resonant high-pass. Trigger from the panel or hits.",TS_MATRIX_FX_SOURCE,
        {"PITCH","RATE","CYCLES","SHAPE","LOW CUT","RESONANCE"},{35,55,59,20,38,48,100}},
    [136]={"waveshapers@","Morph between soft clipping, sine, fold, polynomial, rectifier and hard clipping.",TS_MATRIX_FX_SCULPT,
        {"CURVE","DRIVE","BIAS","ASYMMETRY","BLEND","CUTOFF"},{20,37,50,32,25,92,100}},
    [137]={"wrapfilter","Wrap loud excursions before a resonant cascade. Flavour sweeps low to high.",TS_MATRIX_FX_SCULPT,
        {"DRIVE","WRAP","CUTOFF","Q","STAGES","FLAVOUR"},{56,68,68,62,45,27,92}},
    [138]={"www",NULL,0},
    [139]={"x_filter","Input level moves a cascaded low or high cut. Raise Ripple for a resonant edge.",TS_MATRIX_FX_SCULPT,
        {"FLOOR","RANGE","FOLLOW","RIPPLE","POLES","HIGH PASS"},{28,72,67,30,62,0,100}},
    [140]={"xgroove@","Shape the start and end of a repeating region with an adjustable envelope.",TS_MATRIX_FX_READER,
        {"START","LENGTH","SPEED","ATTACK","RELEASE","CURVE"},{0,76,75,34,58,40,100}},
    /* Community contributions */
    [141]={"abl.crackle@","Sparse impulses / density, intensity and color.",TS_MATRIX_FX_CRACKLE},
    [142]={"abl.modalres@","Excite eight damped modes. Morph from a harmonic string toward an inharmonic plate.",TS_MATRIX_FX_SCULPT,
        {"PITCH","RATIO","DECAY","DAMPING","MATERIAL","WIDTH"},{43,54,86,36,69,60,100}},
    [143]={"abl.wander@","Smooth random movement / map lanes to any card.",TS_MATRIX_FX_MODULATOR},
    [144]={"avdog@","Swept struck resonator with coupled excitation and saturation.",TS_MATRIX_FX_SOURCE,
        {"PITCH","RATE","DECAY","BEND","BODY","DRIVE"},{37,42,56,55,45,32,100}},
    [145]={"choppa@","Wavesets / repeat slices between positive zero crossings.",TS_MATRIX_FX_WAVESET},
    [146]={"chucker@","Jump through stepped slices of the sample, changing the held sample rate.",TS_MATRIX_FX_READER,
        {"SLICE","RATE","CHANCE","REDUCE","SPEED","STEPS"},{0,53,48,22,75,66,100}},
    [147]={"colloquial","Saturate and flutter a narrow-band signal. LoFi lowers sample rate and bit depth.",TS_MATRIX_FX_SCULPT,
        {"TAPE","LOFI","HISS","CRACKLE","WOW","CUTOFF"},{55,37,9,13,23,77,90}},
    [148]={"cstone@","Read a 32-row wavetable with two moving oscillators and crossfade between them.",TS_MATRIX_FX_READER,
        {"ROW A","ROW B","SCAN","SPEED A","SPEED B","BLEND"},{32,64,29,39,44,50,100}},
    [149]={"djrone","Crossfade two decks with three-band isolation. Cue sweeps the EQ from A to B.",TS_MATRIX_FX_PAIRED,
        {"CROSSFADE","LOW","MID","HIGH","CUE","DRIVE"},{42,52,50,49,0,22,100}},
    [150]={"djrone_buff","Varispeed a region through a bit crusher, saturation and a low-pass filter.",TS_MATRIX_FX_READER,
        {"START","LENGTH","SPEED","CRUSH","DRIVE","CUTOFF"},{12,72,59,26,31,71,100}},
    [151]={"efx.stap@","Trace a moving fragment of a clipped, sine-shaped recording at reduced resolution.",TS_MATRIX_FX_ROOM,
        {"TIME","SPEED","CLIP","SINE","DEGRADE","RETURN"},{38,62,41,55,23,44,70}},
    [152]={"efx.step@","Scale-quantized resonant comb, short diffuser and level compensation.",TS_MATRIX_FX_ROOM,
        {"ROOT","SCALE","RESO","DIFFUSE","RETURN","DEGRADE"},{41,58,72,29,52,13,68}},
    [153]={"efx.stnp@","Randomly retune resonant, overdriven echoes and filter the repeat path.",TS_MATRIX_FX_ROOM,
        {"ROOT","SCATTER","DRIVE","CUTOFF","RETURN","RATE"},{44,32,54,73,47,55,64}},
    [154]={"efx.sttp@","Resonate the input before a stepped, all-pass diffused delay.",TS_MATRIX_FX_ROOM,
        {"TIME","PITCH","RESO","DIFFUSE","DEGRADE","RETURN"},{41,49,63,69,25,53,68}},
    [155]={"efx.stxp@","Read a resonant recording through overdrive, sine folding and decimation.",TS_MATRIX_FX_ROOM,
        {"TIME","SPEED","PITCH","DRIVE","DEGRADE","RETURN"},{55,18,34,63,25,53,73}},
    [156]={"ellipsis@","Two moving heads read one filtered loop. Spread the heads apart with Pan.",TS_MATRIX_FX_ROOM,
        {"TIME","SPEED 1","SPEED 2","FEEDBACK","CUTOFF","PAN"},{44,62,30,54,65,87,67}},
    [157]={"erbe@","Modulated reverb. Crossfade the predelay between forward and reversing windows.",TS_MATRIX_FX_ROOM,
        {"SIZE","DECAY","ABSORB","PREDELAY","MOTION","REVERSE"},{58,71,37,34,62,72,61}},
    [158]={"feedbliss","Filtered random motion bends the feedback delay around Offset.",TS_MATRIX_FX_ROOM,
        {"OFFSET","DEPTH","RATE","FEEDBACK","GAIN","SMOOTH"},{31,47,43,67,50,73,60}},
    [159]={"fNw","Four resonant paths shuffle their tuning as they feed each other.",TS_MATRIX_FX_ROOM,
        {"TIME","PITCH","Q","RATE","SCATTER","FEEDBACK"},{44,46,74,52,33,64,74}},
    [160]={"frantz@","Retune a tile bank, step through it on a clock and change sampling resolution.",TS_MATRIX_FX_READER,
        {"TILE","RATE","PITCH SHIFT","REDUCE","COLOUR","SHUFFLE"},{0,34,51,23,50,49,100}},
    [161]={"gongue@","Metallic gong modes. Excite with a strike or a live cable.",TS_MATRIX_FX_SOURCE,
        {"PITCH","RATE","DECAY","INHARMONIC","HARDNESS","INPUT"},{29,26,78,58,37,23,100}},
    [162]={"gutterSynth","Eight tuned delay voices interact in a feedback matrix. Strike or feed the input.",TS_MATRIX_FX_ROOM,
        {"PITCH","INTERACT","SOFTEN","MOTION","SPREAD","EXCITE"},{39,74,41,31,67,62,100}},
    [163]={"jit.ndi@",NULL,0},
    [164]={"kafka2","Independent 40 s tape / delay, scrub and span. Double-click for all three heads.",TS_MATRIX_FX_KAFKA},
    [165]={"kocyu@","Two coordinate pairs steer a cross-coupled pair of filtered, stepped delays.",TS_MATRIX_FX_ROOM,
        {"X 1","Y 1","X 2","Y 2","DEGRADE","RETURN"},{42,71,60,48,21,51,58}},
    [166]={"lk.stutz@","Repeat short stereo fragments. Offset the rates and speeds between channels.",TS_MATRIX_FX_READER,
        {"RATE","SPEED","RATE SPREAD","SPEED SPREAD","RAMP","FADE"},{55,75,7,12,27,24,100}},
    [167]={"lpg@","Low-pass gate / follow transients, decay and VCA balance.",TS_MATRIX_FX_LPG},
    [168]={"oer_prcs","Drift through a recording while a moving resonant filter follows the playback head.",TS_MATRIX_FX_READER,
        {"START","LENGTH","SPEED","MOTION","DRIVE","RESONANCE"},{0,81,72,33,32,65,100}},
    [169]={"r_seqh","Six-step slice sequencer with probabilistic rests and reversals.",TS_MATRIX_FX_READER,
        {"START","LENGTH","STEPS","RATE","PROBABILITY","REVERSE"},{0,91,80,52,86,31,100}},
    [170]={"rc_cocolase","Shuttle / two reversible readers. Load a tile or connect live audio.",TS_MATRIX_FX_SHUTTLE},
    [171]={"rndloop","Pick a new loop within the position spread on clock pulses.",TS_MATRIX_FX_READER,
        {"POSITION","WINDOW","PITCH SHIFT","RATE","CHANCE","SPREAD"},{23,24,50,41,67,61,100}},
    [172]={"romb","Cut lows and highs inside a modulated four-line room. Trail stretches the tail.",TS_MATRIX_FX_ROOM,
        {"SIZE","TRAIL","LOW CUT","HIGH CUT","SHIMMER","WIDTH"},{41,64,26,80,24,90,64}},
    [173]={"sev@","Trigger a probabilistic partial cluster with detuned stereo echoes.",TS_MATRIX_FX_ROOM,
        {"ROOT","RATE","CHANCE","DETUNE","DECAY","ECHO"},{42,37,71,23,36,57,100}},
    [174]={"snare@","Tuned snare body with a filtered noise tail and a short click.",TS_MATRIX_FX_SOURCE,
        {"PITCH","RATE","DECAY","NOISE","TONE","SNAP"},{44,40,36,67,52,53,100}},
    [175]={"tst_ingp",NULL,0},
    [176]={"ultrasound@","Excite a capped high resonance with signal and noise. Track follows input level.",TS_MATRIX_FX_SCULPT,
        {"CUTOFF","Q","CAP","NOISE","TRACK","WIDTH"},{75,84,53,12,16,42,100}},
    [177]={"velour@","Transient-triggered sine and sinc clusters over a stepped input texture.",TS_MATRIX_FX_SCULPT,
        {"THRESHOLD","CLUSTER","RATE","WIDTH","SHAPE","DECAY"},{23,56,38,66,40,52,90}},
};
const TsAct *ts_act(int id)
{return id>0 && id<=TS_ACT_COUNT?&acts[id]:NULL;}
const char *ts_matrix_effect_title(const TsMatrixEffectControls *c)
{
    const TsAct *p=ts_act(c->act);
    return p && p->type==c->type?p->name:ts_matrix_effect_name(c->type);
}
int ts_act_default_id(int type)
{
    switch(type){
    case TS_MATRIX_FX_SOURCE:return 111;
    case TS_MATRIX_FX_SCULPT:return 82;
    case TS_MATRIX_FX_ROOM:return 24;
    case TS_MATRIX_FX_READER:return 166;
    case TS_MATRIX_FX_PAIRED:return 107;
    case TS_MATRIX_FX_SPECTRA:return 35;
    case TS_MATRIX_FX_FIELD:return 119;
    case TS_MATRIX_FX_UTILITY:return 83;
    default:return 0; /* act family */
    }
}
static float pp_hz(float x){return 20.f*exp2f(7*x);}
static float pp_rate(float x){return 12*x*x;}
void ts_act_format(const TsAct *p,int axis,float x,char *s,size_t size)
{
    if(!p || axis<0 || axis>=6 || !p->control[axis]){snprintf(s,size,"-");return;}
    const char *name=p->control[axis];
    if(!strcmp(name,"PITCH") || !strcmp(name,"ROOT") || !strcmp(name,"CARRIER") ||
       !strcmp(name,"OSC A") || !strcmp(name,"OSC B"))
        snprintf(s,size,"%s %.1f HZ",name,pp_hz(x));
    else if(!strcmp(name,"SEMITONES") || !strcmp(name,"PITCH SHIFT"))
        snprintf(s,size,"%s %+.1f",name,x*48-24);
    else if(!strcmp(name,"KEY") && p==&acts[130])snprintf(s,size,"KEY %d",(int)roundf(24*x)+1);
    else if(!strcmp(name,"SIGNAL") && p==&acts[25]){
        static const char *const signal[]={"SINE","TRIANGLE","PINK","WHITE","CLICKS"};
        snprintf(s,size,"%s",signal[(int)roundf(4*x)]);
    }
    else if(!strcmp(name,"PAIR"))snprintf(s,size,"PAIR %s",x>.5f?"3 + 4":"1 + 2");
    else if(!strcmp(name,"FORMAT")){
        static const char *const mode[]={"A > AMBIX","A > FUMA","AMBIX > A","FUMA > A","FUMA > AMBIX","AMBIX > FUMA"};
        snprintf(s,size,"%s",mode[(int)roundf(5*x)]);
    }else if(!strcmp(name,"AZIMUTH") || !strcmp(name,"ROTATE") || !strcmp(name,"ROTATION"))
        snprintf(s,size,"%s %+.0f DEG",name,360*x-180);
    else if(!strcmp(name,"ELEVATION") || (!strcmp(name,"TILT") && p->type==TS_MATRIX_FX_FIELD))
        snprintf(s,size,"%s %+.0f DEG",name,180*x-90);
    else if(!strcmp(name,"RATE")){
        if(x<.001f)snprintf(s,size,"RATE MANUAL");
        else snprintf(s,size,"RATE %.2f HZ",pp_rate(x));
    }else if(!strcmp(name,"CUTOFF"))snprintf(s,size,"CUTOFF %.0f HZ",25*exp2f(9*x));
    else snprintf(s,size,"%s %.0f%%",name,100*x);
}
int ts_act_fields(int type)
{return ts_act_program(type)?3:type==TS_MATRIX_FX_KAFKA?K_COUNT:type==TS_MATRIX_FX_FLOP?F_COUNT:0;}
int ts_act_steps(int type,int field)
{
    static const int kafka[]={100,100,100,100,9,100,9,100,100,1,1,100,7,100,100,100};
    static const int flop[]={1,1,7,100,100,100,100,6,1,1};
    if(field<0 || field>=ts_act_fields(type))return 0;
    if(ts_act_program(type))return 100;
    return type==TS_MATRIX_FX_KAFKA?kafka[field]:flop[field];
}
const char *ts_act_label(int type,int field)
{
    static const char *const kafka[]={"LEVEL 1","FEEDBACK 1","LEVEL 2","FEEDBACK 2","PITCH 2","LEVEL 3",
        "PITCH 3","WOW","DROP","STEREO","DUCK","SENSITIVITY","FILTER","CUTOFF","Q","FILTER GAIN"};
    static const char *const flop[]={"ONE SHOT","REVERSE","LOOKUP","ENV SCALE","START RAMP","LENGTH RAMP","PITCH RAMP",
                                     "MODE","EDIT END","KEEP TIME"};
    if(field<0 || field>=ts_act_fields(type))return "";
    if(ts_act_program(type))return acts[ts_act_default_id(type)].control[field+3];
    return type==TS_MATRIX_FX_KAFKA?kafka[field]:flop[field];
}
static void act_defaults(TsMatrixEffectControls *c)
{
    c->mix=1;
    switch(c->type){
    case TS_MATRIX_FX_KAFKA:{
        static const uint8_t start[K_COUNT]={65,25,34,15,7,22,5,8,5,1,0,50,1,89,16,55};
        memcpy(c->knob,start,sizeof start);
        c->a=.035f;c->b=.009f;c->c=.085f;c->mix=.72f;
        break;
    }
    case TS_MATRIX_FX_FLOP:c->a=0;c->b=1;c->c=.5f;c->knob[F_FADE]=10;c->knob[F_MODE]=3;c->knob[F_LOOKUP]=1;break;
    case TS_MATRIX_FX_CHORUS:c->a=.32f;c->b=.4f;c->c=.21f;c->mix=.52f;break;
    case TS_MATRIX_FX_DRIVE:c->b=.5f;c->c=.8f;break;
    case TS_MATRIX_FX_CHEBY:c->a=.2f;c->b=.6f;c->c=.55f;break;
    case TS_MATRIX_FX_LPG:c->a=.35f;c->b=.35f;c->c=.6f;break;
    case TS_MATRIX_FX_BROWN:case TS_MATRIX_FX_NOIZE:case TS_MATRIX_FX_CRACKLE:
        c->a=.55f;c->b=.4f;c->c=.45f;break;
    case TS_MATRIX_FX_DEGRADE:c->a=.38f;c->b=.16f;c->c=.44f;break;
    case TS_MATRIX_FX_PRDELAY:c->a=.21f;c->b=.28f;c->c=.35f;c->mix=.6f;break;
    case TS_MATRIX_FX_SVF:c->a=.58f;c->b=.32f;c->c=0;break;
    case TS_MATRIX_FX_LIMI:c->a=.55f;c->b=.42f;c->c=.5f;break;
    }
}
/* These are editable Modulator configurations. Once inserted, the normal
   project codec owns the points, timing, gesture takes and assignments. */
static void pp_step_lane(TsModLane *l,unsigned n,int binary)
{
    l->count=0;l->smooth=0;
    for(unsigned i=0;i<n;i++){
        l->seed=l->seed*1664525u+1013904223u;
        float y=binary?(float)(l->seed>>31):i/(float)(n-1);
        l->point[l->count++]=(TsModPoint){i/(float)n,y};
        l->point[l->count++]=(TsModPoint){(i+.997f)/n,y};
    }
    l->point[l->count++]=(TsModPoint){1,l->point[0].y};
}
static void pp_motion(TsMatrixEffectControls *c,int id,unsigned j)
{
    TsModControls *m=&c->modulation;
    TsModLane *l=m->lane+j;
    switch(id){
    case 1:case 80:case 112:case 128:{
        static const char *const axes[]={"X","Y","INVERSE X","INVERSE Y"};
        m->surface.x=m->surface.y=.5f;
        if(id==80 || id==112){
            m->surface.stored=15;
            for(int k=0;k<4;k++){
                m->surface.corner[k][j]=id==80?(float)(j==(unsigned)k):((j+k)%4)/3.f;
                snprintf(m->surface.title[k],sizeof m->surface.title[k],"%s %c",id==80?"Node":"Scene",'A'+k);
            }
        }
        if(id==1)snprintf(l->name,sizeof l->name,"%s",axes[j]);
        l->driver=TS_DRIVER_FADER;
        l->manual=id==128?(j+1)*.18f:ts_mod_blend(&m->surface,.5f,.5f,j);
        break;
    }
    case 7:case 99:
        pp_step_lane(l,id==7?4+2*j:16,id==99);
        l->timing=TS_MOD_TEMPO;l->beats=4+j;break;
    case 9:case 90:
        ts_mod_rhythm(l,TS_RHYTHM_EUCLID,id==9?16:5+2*j,id==9?1:2+j,id==9?j*3:j,100);
        l->beats=id==9?4:(5+2*j)*.25f;
        break;
    case 21:case 127:
        l->seconds=(id==21?60:30)*(1+j);l->mode=id==21?TS_MOD_ONESHOT:TS_MOD_LOOP;
        l->restart=TS_RESTART_HOME;l->smooth=id==21?0:.49f;
        l->count=id==21?2:5;
        for(unsigned k=0;k<l->count;k++)
            l->point[k]=(TsModPoint){k/(float)(l->count-1),id==21?(float)k:(float)((j+k*3)%4)/3};
        break;
    case 23:
        l->manual=.5f;l->driver=TS_DRIVER_FADER;break;
    case 27:case 108:{
        int pulse=id==108;
        l->seconds=pulse?.09f+.19f*j:.4f+.6f*j;
        l->restart=pulse || j<2?TS_RESTART_KEY:TS_RESTART_HIT;
        l->mode=TS_MOD_ONESHOT;l->smooth=.06f;
        l->count=4;
        l->point[0]=(TsModPoint){0,pulse && j!=2?1:0};
        l->point[1]=(TsModPoint){pulse?.04f:.09f+j*.11f,pulse && j==2?.04f:1};
        l->point[2]=(TsModPoint){pulse?.97f:.61f,pulse?(j==3 || j==2?1:0):.46f};
        l->point[3]=(TsModPoint){1,0};
        if(pulse && !j)l->point[2].x=.06f;
        break;
    }
    case 115:{
        static const char *const axis[]={"AZIMUTH","ELEVATION","DISTANCE","WIDTH"};
        snprintf(l->name,sizeof l->name,"%s",axis[j]);
        l->seconds=24;l->smooth=.26f;l->count=33;
        for(int k=0;k<33;k++){
            float t=k/32.f;
            l->point[k]=(TsModPoint){t,j?.5f+.32f*sinf(6.2831853f*(t*j-.19f*j)):t};
        }
        break;
    }
    case 61:case 102:
        l->seconds=id==61?11:4;
        l->smooth=id==61?.81f:.1f;
        for(int k=0;k<17;k++){
            float t=k/16.f;
            l->point[k]=(TsModPoint){t,.5f+.47f*sinf(6.2831853f*(t*(1+(j&1))+.25f*j))};
        }
        break;
    case 71:
        ts_mod_rhythm(l,TS_RHYTHM_HOLD,8+j,8+j,0,100);l->beats=2+j*.5f;break;
    case 89:
        c->a=.16f;c->b=.4f;m->audio_amount=1;
        l->driver=TS_DRIVER_FADER;l->manual=1-j*.19f;
        break;
    default:ts_mod_shape(l,j,17);break;
    }
    l->frequency=1/l->seconds;
}
int ts_act_setup(TsMatrixEffectControls *c,int id)
{
    const TsAct *p=ts_act(id);
    if(!c || !p || !p->type || c->type!=p->type || !c->id)return 0;
    c->act=(uint8_t)id;
    if(ts_act_program(c->type)){
        c->a=.01f*p->initial[0];c->b=.01f*p->initial[1];c->c=.01f*p->initial[2];
        memcpy(c->knob,p->initial+3,3);c->mix=.01f*p->initial[6];
        return 1;
    }
    const char *name=p->name;
    switch(c->type){
    case TS_MATRIX_FX_UTILITY:c->a=c->b=c->c=.5f;c->mix=1;break;
    case TS_MATRIX_FX_RING:c->a=.26f;c->b=0;c->c=.26f;break;
    case TS_MATRIX_FX_CHORD_GRAIN:
        c->b=.68f;c->c=!strcmp(name,"gg.rainer")?0:.25f;break;
    case TS_MATRIX_FX_WAVESET:c->a=.06f;c->b=.45f;c->c=.24f;break;
    case TS_MATRIX_FX_SHUTTLE:c->a=.75f;c->b=.25f;c->c=.68f;break;
    case TS_MATRIX_FX_MODULATOR:{
        TsModControls *m=&c->modulation;
        if(id==71){
            m->count=8;
            for(unsigned j=4;j<m->count;j++){
                ts_mod_lane_default(m->lane+j,j);m->lane[j].seed^=c->id;
            }
        }
        if(!strcmp(name,"chaos"))return ts_mod_attractor(m,0,0,c->id);
        for(unsigned j=0;j<m->count;j++){
            TsModLane *l=m->lane+j;
            snprintf(l->name,sizeof l->name,"%s %u",name,j+1);
            l->seconds=2.f+j;l->frequency=1/l->seconds;
            if(!strcmp(name,"bandfollower")){
                l->band=j+1;l->response=1;l->attack=.09f;l->release=.36f;
            }else if(!strcmp(name,"euclid") || !strcmp(name,"walk") || !strcmp(name,"random@")){
                int kind=!strcmp(name,"euclid")?TS_RHYTHM_EUCLID:!strcmp(name,"walk")?TS_RHYTHM_WALK:TS_RHYTHM_HOLD;
                if(!ts_mod_rhythm(l,kind,16,3+2*j,j,100))return 0;
            }else if(!strcmp(name,"pulse@")){
                l->timing=TS_MOD_TEMPO;l->beats=1+j;ts_mod_shape(l,3,9);
            }else if(!strcmp(name,"abl.wander@")){
                l->seconds=9+4*j;l->frequency=1/l->seconds;ts_mod_shape(l,2,17);l->smooth=.96f;
            }else if(!strcmp(name,"frack")){
                l->driver=TS_DRIVER_FADER;l->manual=.5f;
                snprintf(l->name,sizeof l->name,"%s%s",j>=2?"INV ":"",j%2?"Y":"X");
            }else pp_motion(c,id,j);
        }
        break;
    }
    }
    return ts_matrix_effect_valid(c);
}
