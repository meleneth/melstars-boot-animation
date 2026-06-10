const WIDTH = 1280;
const HEIGHT = 960;
const BUFHEIGHT = HEIGHT + 3;
const RANDLINE = HEIGHT + 1;
const FLAMEPIX = 254;
const NUM_STARS = 1200;

let flameBuffer = [];
let flamePal = [];
let stars = [];
let angle = 0;

const config = {
    type: Phaser.AUTO,
    width: WIDTH,
    height: HEIGHT,
    backgroundColor: '#000000',
    scene: {
        preload,
        create,
        update
    },
    fps: {
        target: 30,
        forceSetTimeOut: true
    }
};

new Phaser.Game(config);

function preload() {}

function create() {
    // Init flame buffer
    for (let y = 0; y < BUFHEIGHT; y++) {
        flameBuffer[y] = [];
        for (let x = 0; x < WIDTH; x++) {
            flameBuffer[y][x] = 0;
        }
    }

    // Init palette
    for (let i = 0; i < FLAMEPIX; i++) {
        let r = i;
        let g = 255 - i;
        let b = (i + Math.floor(Math.random() * 80)) % 255;
        flamePal[i] = Phaser.Display.Color.GetColor(r, g, b);
    }

    flamePal[0] = Phaser.Display.Color.GetColor(0, 0, 0);

    // Init stars
    for (let i = 0; i < NUM_STARS; i++) {
        stars[i] = {
            x: ((Math.random() * 320) - 160) * 3,
            y: ((Math.random() * 320) - 160) * 3,
            z: ((Math.random() * 128) - 64) * 5
        };
    }

    this.tx = this.textures.createCanvas('flame', WIDTH, HEIGHT);
    this.img = this.add.image(5, 5, 'flame').setOrigin(0, 0);
}

function update() {
    doStars();
    doFyre();
    renderFyre(this.tx);
    this.tx.refresh();
    angle += 1.5;
}

function doStars() {
    const cx = WIDTH / 2;
    const cy = HEIGHT / 2;

    for (let i = 0; i < NUM_STARS; i++) {
        let s = stars[i];

        // Apply rotation in 3D
        let rx = s.x;
        let ry = s.y;
        let rz = s.z;

        [ry, rz] = rotate2D(ry, rz, angle / 20);
        [rx, rz] = rotate2D(rx, rz, angle / 20);
        [rx, ry] = rotate2D(rx, ry, angle / 20);

        // Perspective projection
        let px = Math.floor((256 * rx) / (rz - 1024) + cx);
        let py = Math.floor((256 * ry) / (rz - 1024) + cy);

        if (px >= 0 && px < WIDTH && py >= 0 && py < HEIGHT) {
            flameBuffer[py][px] = FLAMEPIX;
        }
    }
}

function rotate2D(a, b, ang) {
    let cosA = Math.cos(ang);
    let sinA = Math.sin(ang);
    return [cosA * a - sinA * b, sinA * a + cosA * b];
}

function doFyre() {
    for (let y = 1; y < HEIGHT - 1; y++) {
        for (let x = 1; x < WIDTH - 1; x++) {
            let val = (
                flameBuffer[y][x - 1] +
                flameBuffer[y][x + 1] +
                flameBuffer[y - 1][x] +
                flameBuffer[y + 1][x]
            ) >> 2;

            flameBuffer[y][x] = val > 0 ? val - 1 : 0;
        }
    }
}

function renderFyre(texture) {
    let ctx = texture.getContext();
    let imgData = ctx.getImageData(0, 0, WIDTH, HEIGHT);
    let data = imgData.data;

    for (let y = 0; y < HEIGHT; y++) {
        for (let x = 0; x < WIDTH; x++) {
            let index = y * WIDTH + x;
            let val = flameBuffer[y][x];
            let color = flamePal[val];

            let r = (color >> 16) & 0xFF;
            let g = (color >> 8) & 0xFF;
            let b = color & 0xFF;

            data[index * 4 + 0] = r;
            data[index * 4 + 1] = g;
            data[index * 4 + 2] = b;
            data[index * 4 + 3] = 255;
        }
    }

    ctx.putImageData(imgData, 0, 0);
}
