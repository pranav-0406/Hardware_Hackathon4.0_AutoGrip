#include "../firmware/PS01Offline/Decision.h"
#include <cassert>
using namespace ps01;
int main() {
  const char *names[]={"other","empty","rigid","delicate"};
  float scores[]={.01f,.02f,.96f,.01f};
  assert(classify(names,scores)==Rigid);
  scores[2]=.75f;
  assert(classify(names,scores)==Reject);
  scores[2]=NAN;
  assert(classify(names,scores)==Reject);
  scores[2]=.96f;
  names[0]="rigid";
  assert(classify(names,scores)==Reject);
  Cycle c;
  auto check=[&](char cmd,Label l,const char *answer) {
    assert(!strcmp(c.step(cmd,l),answer));
  };
  check('s',Other,"HOLD");
  check('s',Empty,"HOLD");
  check('s',Reject,"HOLD");
  check('v',Rigid,"HOLD");
  check('s',Rigid,"SELECT_A_V_JAW");
  check('v',Rigid,"HOLD");
  check('s',Rigid,"SELECT_A_V_JAW");
  check('b',Rigid,"HOLD");
  check('s',Delicate,"SELECT_B_FLEXIBLE");
  check('b',Empty,"BASELINE_EMPTY");
  check('v',Rigid,"HOLD");
  check('s',Rigid,"SELECT_A_V_JAW");
  check('b',Empty,"BASELINE_EMPTY");
  check('v',Empty,"HOLD");
  check('s',Delicate,"SELECT_B_FLEXIBLE");
  check('b',Empty,"BASELINE_EMPTY");
  check('v',Delicate,"RELEASE_OBSERVED");
  check('v',Delicate,"HOLD");
  assert(sourcePixel(0)==361 && sourcePixel(9215)==238*320+278);
}
