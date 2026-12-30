#include <assert.h>
#include <stdio.h>
#include "trainer.h"
#include "menu.h"

static void down(Button *b, uint32_t at) {
    assert(poll_button(b,true,at)==NONE);
    assert(poll_button(b,true,at+31)==NONE);
}

int main(void) {
    Button b={0};
    assert(poll_button(&b,true,0)==NONE);
    assert(poll_button(&b,false,8)==NONE);
    assert(poll_button(&b,false,80)==NONE);
    down(&b,100);
    assert(poll_button(&b,false,2099)==NONE);
    assert(poll_button(&b,false,2130)==KNOWN);
    down(&b,3000);
    assert(poll_button(&b,true,4999)==NONE);
    assert(poll_button(&b,true,5000)==DIFFICULT);
    assert(poll_button(&b,true,8000)==NONE);
    assert(poll_button(&b,false,8500)==NONE);
    assert(poll_button(&b,false,8540)==NONE);
    down(&b,UINT32_MAX-300);
    assert(poll_button(&b,false,1699)==NONE);
    assert(poll_button(&b,false,1730)==DIFFICULT);

    Trainer t={.count=COUNT};
    schedule(&t);
    assert(!apply(&t,NONE) && t.current==0 && t.due[0]==3);
    assert(apply(&t,DIFFICULT) && t.marked && t.current==0 && t.due[0]==1);
    assert(!apply(&t,DIFFICULT));
    assert(apply(&t,MORNING) && t.current==1 && !t.marked);
    assert(apply(&t,MORNING) && t.current==0 && t.due[0]==5);
    assert(apply(&t,KNOWN) && t.current==2 && t.due[0]==UINT32_MAX);
    for (int i=0; i<150; i++) {
        assert(apply(&t,MORNING));
        assert(t.current>0 && t.current<COUNT);
    }
    for (int i=1; i<COUNT; i++) assert(t.stage[i]>0);
    for (int i=1; i<COUNT; i++) {
        assert(t.current<COUNT);
        assert(t.due[t.current]!=UINT32_MAX);
        assert(apply(&t,KNOWN));
    }
    assert(t.current==NO_CARD && !apply(&t,MORNING) && !apply(&t,KNOWN));
    LevelMenu menu={.choice=RANDOM};
    assert(poll_menu(&menu,true,false,100)==MENU_WAIT);
    assert(poll_menu(&menu,true,false,131)==MENU_WAIT);
    assert(poll_menu(&menu,false,false,200)==MENU_WAIT);
    assert(poll_menu(&menu,false,false,231)==MENU_REDRAW && menu.choice==BEGINNER);
    assert(poll_menu(&menu,false,true,300)==MENU_WAIT);
    assert(poll_menu(&menu,false,true,331)==MENU_WAIT);
    assert(poll_menu(&menu,false,false,400)==MENU_WAIT);
    assert(poll_menu(&menu,false,false,431)==MENU_CHOOSE);
    menu=(LevelMenu){.choice=ADVANCED,.active=UINT32_MAX-100};
    assert(poll_menu(&menu,false,false,14898)==MENU_WAIT);
    assert(poll_menu(&menu,false,false,14899)==MENU_TIMEOUT && menu.choice==ADVANCED);
    menu=(LevelMenu){0};
    assert(poll_menu(&menu,false,true,100)==MENU_WAIT);
    assert(poll_menu(&menu,false,true,131)==MENU_WAIT);
    assert(poll_menu(&menu,false,true,2099)==MENU_WAIT);
    assert(poll_menu(&menu,false,true,2100)==MENU_POWER_OFF);
    assert(poll_menu(&menu,false,false,2200)==MENU_WAIT);
    assert(poll_menu(&menu,false,false,2231)==MENU_WAIT);
    puts("Button thresholds, bounce, rollover, difficult, reviews and exhaustion: OK");
    puts("Menu wrap, choose, idle timeout, rollover and PWR hold: OK");
}
