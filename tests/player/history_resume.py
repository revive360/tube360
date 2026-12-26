"""Exercise the real navigation parser, Video conversion and UI request boundary.

A half-watched ten-minute account-history item must start at 300 seconds.
Dates occupy field10 in the 0.4.1 protocol; the optional bookmark is field14.
No network, SDL or GPU is needed. --mutants checks both integration regressions.
"""
from pathlib import Path
import argparse
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--mutants', action='store_true')
args = parser.parse_args()
nav = (root/'client/src/navigation.hpp').read_text()
main = (root/'client/src/main.cpp').read_text()
context = (root/'client/src/ui_context.hpp').read_text()
item = nav[nav.index('struct NavItem {'):nav.index('struct NavPage :')]
parse = nav[nav.index('  static bool parse('):nav.index('  void arrived(')]
video = next(line for line in main.splitlines() if line.startswith('struct Video {'))
request = main[main.index('  auto requestVideo ='):main.index('  if(localUI.corrupt)')]
wrapper = next(line for line in context.splitlines() if 'void requestVideo(const Video&' in line)
source = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <functional>
#include <string>
#include <vector>
#include "net.hpp"
#include "yt/membership.hpp"
#include "local_library.hpp"
''' + video + '\n' + item + r'''
struct NavPage {
 std::string title,subtitle,image,channelId,banner,historyVideo,laterVideo,musicSource,kind="history",id,error,description;
 bool subscribed=false,more=false,music=false,verified=false,sortable=false,subscribedKnown=true;
 int offset=0;std::vector<NavItem> items,channels;
};
struct Navigation {''' + parse + r'''};
struct UiRequest {std::function<void(const Video&,double)> requestVideoFn;
''' + wrapper + r'''
};
int main() {
 enum {HOME,NAV};int screen=NAV,cat=0;bool inResults=false;
 struct Shelf {std::string kind="home";};std::vector<Shelf> cats(1);
 struct Account {bool signedIn()const{return true;}}account;
 struct Nav {std::vector<NavPage> pages{NavPage{}};NavPage& page(){return pages.back();}}nav;
 struct Local {local::Library library;Video pending;double resumeAt=0;int selected=0;bool resume=false;}localUI;
 bool mini=false,expanded=false;Video playing;auto miniExpand=[&]{expanded=true;};
 double opened=-1;auto startVideo=[&](const Video&,double t,bool){opened=t;};
''' + request + r'''
 UiRequest ui{requestVideo};
 auto open=[&](const std::string& bookmark,bool extended=true, std::string kind="history", std::string style="") {
  NavPage page;page.kind=kind;
  std::string body="ok\tHistory\t\t\t0\t0\t\t\t\t\nvideo\tvideo000001\tFixture\tFixture\t600\tvideo000001\t\t\t\t"+style+"\t2026-12-07\t1\t123 views\tDescription";
  if(extended)body+="\t"+bookmark;
  body+="\n";
  assert(Navigation::parse(body,page) && page.items.size()==1);
  assert(page.items[0].date=="2026-12-07" && page.items[0].verified);
  if(kind=="uploads" && bookmark=="private")assert(page.items[0].privacy=="private");
  opened=-1;ui.requestVideo(page.items[0].video());return opened;
 };
 assert(open("300")==300 && "half-watched account history must resume at300");
 assert(open("173")==173);
 assert(open("173.5")==173.5);
 assert(open("173",true,"history","short")==0);
 assert(open("173",true,"uploads")==0);
 assert(open("private",true,"uploads")==0);
 assert(open("173junk")==0 && open("-1")==0);
 assert(open("600")==0); // Completed videos restart.
 assert(open("",false)==0); // Legacy rows omit the extension.
 assert(open("nan")==0); // Invalid positions cannot become a seek.
 mini=true;playing.id="video000001";assert(open("300")==-1 && expanded);
}
'''
with tempfile.TemporaryDirectory(prefix='tube360-history-resume-') as tmp:
    folder = Path(tmp)
    variants = [('fixed', source, False)]
    if args.mutants:
        variants += [
            ('zero-default', source.replace('double t = -1', 'double t = 0'), True),
            ('date-as-position', source.replace('f[14].c_str()', 'f[10].c_str()'), True),
        ]
    for name, code, fails in variants:
        cpp, binary = folder/(name+'.cpp'), folder/name
        cpp.write_text(code)
        subprocess.run(['c++','-std=c++20','-Wall','-Wextra','-Werror','-Wno-missing-field-initializers',
                        '-I'+str(root/'client/src'),'-I'+str(root/'client/third_party'),str(cpp),'-o',str(binary)],check=True)
        result = subprocess.run([str(binary)],text=True,capture_output=True)
        if fails:
            assert result.returncode != 0 and 'half-watched account history' in result.stderr, (name,result.stderr)
            print('PASS rejected '+name+' at the actual resume assertion')
        else:
            assert result.returncode == 0, result.stderr
            print('PASS actual navigation -> Video -> UI request resumes300s; completed, legacy and invalid start0')
