#include "../firmware/PS01Offline/Decision.h"
#include <cassert>
using namespace ps01;
int main() {
  const char *names[]={"solder_spool","empty","terminal_block"};
  float scores[]={.02f,.02f,.96f};
  assert(classify(names,scores)==TerminalBlock);
  scores[2]=.75f;
  assert(classify(names,scores)==Reject);
  scores[2]=NAN;
  assert(classify(names,scores)==Reject);
  scores[2]=.96f;
  names[0]="terminal_block";
  assert(classify(names,scores)==Reject);
  Cycle c;
  auto check=[&](char cmd,Label l,const char *answer) {
    assert(!strcmp(c.step(cmd,l),answer));
  };
  check('s',Empty,"HOLD");
  check('s',Reject,"HOLD");
  check('v',TerminalBlock,"HOLD");
  check('s',TerminalBlock,"CONFIRMED_TERMINAL_BLOCK");
  check('v',TerminalBlock,"HOLD");
  check('s',TerminalBlock,"CONFIRMED_TERMINAL_BLOCK");
  check('b',TerminalBlock,"HOLD");
  check('s',SolderSpool,"CONFIRMED_SOLDER_SPOOL");
  check('b',Empty,"BASELINE_EMPTY");
  check('v',TerminalBlock,"HOLD");
  check('s',TerminalBlock,"CONFIRMED_TERMINAL_BLOCK");
  check('b',Empty,"BASELINE_EMPTY");
  check('v',Empty,"HOLD");
  check('s',SolderSpool,"CONFIRMED_SOLDER_SPOOL");
  check('b',Empty,"BASELINE_EMPTY");
  check('v',SolderSpool,"RELEASE_OBSERVED");
  check('v',SolderSpool,"HOLD");
  assert(sourcePixel(0)==361 && sourcePixel(9215)==238*320+278);
}
