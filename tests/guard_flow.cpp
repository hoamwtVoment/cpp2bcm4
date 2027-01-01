#include <cstdio>
int logbook;
struct G {
    int id;
    G(int x):id(x){}
    ~G() {logbook=logbook*10+id;}
};
int rec(int i) {
    G item(i);
    if(i==1) return 4;
    return rec(i-1)+i;
}
int main() {
    for (G a(9); !logbook;) {
        G b(8);
        switch(1) {
        case 1: {G c(7); continue;}
        }
        G never(6);
    }
    std::printf("%d,",logbook);
    logbook=0;
    if(G f(1); f.id==1) {G g(2);}
    int r=rec(3);
    std::printf("%d,%d",logbook,r);
}
