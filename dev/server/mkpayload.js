const fs=require('fs');
const code=`#include <pa2d.h>
using namespace pa2d;
int main() {
    Window win(640, 480, "Compiled");
    Canvas c(640, 480, 0xFF101010);
    win.show();
    for (int i = 0; i < 90 && !win.isClosed(); ++i) {
        c.clear(0xFF101010);
        c.circle(320, 240, 40 + i, 0xCC6EE7F9_fill + 1_w);
        c.text(24, 24, "compiled on server", 20, 0xFFFFFFFF);
        win.render(c);
    }
    return 0;
}
`;
fs.writeFileSync('payload.json', JSON.stringify({code}), 'utf8');
console.log('written', code.length);
