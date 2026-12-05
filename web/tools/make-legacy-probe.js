const fs = require('fs');
const code = `#include <pa2d.h>
using namespace pa2d;
int main(){Window w(320,200,"legacy");Canvas c(320,200,0xFF101010);w.show();
while(!w.isClosed()){c.clear(0xFF101010);c.circle(160,100,60,0xFF22D3EE_fill);w.render(c);}
return 0;}`;
fs.writeFileSync('tools/legacy-probe.json', JSON.stringify({ code, mode: 'legacy' }));
console.log('written', JSON.stringify({ code, mode: 'legacy' }).length);