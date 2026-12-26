#pragma once
#include "search_worker.hpp"
#include "text_input.hpp"

struct SearchUI {
    yt::search::Filters filters, draft;
    bool filterOpen=false, listFocus=false;
    int filterRow=0, keyRow=0, keyCol=0, selected=0;
    search::Worker worker;
    struct Entry { std::string text, shown; bool recent=false; };
    std::vector<Entry> entries;
    std::vector<std::string> remote;
    std::string lastQuery, lastLanguage;
    bool lastActive=false;
    uint64_t fontRevision=0;
    float listWidth=0;
    std::string fieldQuery, fieldText;
    uint64_t fieldFontRevision=0;
    float fieldWidth=-1, fieldAdvance=0;
    i18n::Lang cachedLanguage=i18n::Lang::EN;
    std::string heading;
    // Resultados ao vivo (busca instantânea): main.cpp aponta para a lista do pedido que corre enquanto se digita; aqui ficam só os 3 primeiros
    // vídeos comuns, que dividem o painel da direita com as sugestões (4 linhas no lugar de 8). Na tela estreita (4:3) não há espaço: só as sugestões.
    static constexpr int instantMax=3, suggestionsWithInstant=4;
    const std::vector<Video>* instant=nullptr; bool instantDirect=true;
    std::vector<Video> instantShown;
    bool picked=false; Video pickedVideo;  // A num resultado: o vídeo para abrir (a UiContext consome)
    int suggestionRows() const { return instantShown.empty() ? int(entries.size()) : std::min(suggestionsWithInstant,int(entries.size())); }
    int listCount() const { return suggestionRows()+int(instantShown.size()); }
    void resetFocus() { keyRow=keyCol=selected=0; listFocus=false; }
    void refreshInstant(bool active) {
        instantShown.clear();
        if (!active || !instant || ui::narrow) return;
        // Foco numa sugestão que ficaria escondida (as sugestões caem de 8 para 4 linhas com os resultados): os resultados esperam o foco voltar às 4 primeiras.
        // Sem isto o índice do foco passaria a apontar para um vídeo e o A abriria o vídeo em vez de buscar a sugestão.
        if (listFocus && selected>=suggestionsWithInstant && selected<int(entries.size())) return;
        for (const auto& v:*instant) {
            if (v.shortForm || v.id.size()!=11 || v.title.empty()) continue;
            instantShown.push_back(v);
            if (int(instantShown.size())==instantMax) break;
        }
    }
    // Enter no teclado físico ou A na lista: o item em foco é uma sugestão (devolve o texto) ou um resultado (marca `picked`).
    std::string choose() {
        if (!listFocus || selected>=listCount()) return {};
        if (selected<suggestionRows()) return entries[selected].text;
        pickedVideo=instantShown[size_t(selected-suggestionRows())]; picked=true;
        return {};
    }
    static K value(const yt::search::Filters& f,int row) {
        const K types[]={K::AllResults,K::Videos,K::Channel,K::Playlists,K::Live};
        const K durations[]={K::SearchAny,K::SearchShort,K::SearchMedium,K::SearchLong};
        const K dates[]={K::SearchAny,K::SearchToday,K::SearchWeek,K::SearchMonth,K::SearchYear};
        const K orders[]={K::SearchRelevance,K::SearchViews};
        return row==0 ? types[f.type] : row==1 ? durations[f.duration] : row==2 ? dates[f.date] : orders[f.order];
    }
    static std::string summary(const yt::search::Filters& f,i18n::Lang lang) {
        std::string out;
        const int values[]={f.type,f.duration,f.date,f.order};
        for (int row=0;row<4;++row) if (values[row]) {
            if (!out.empty()) out+=" · ";
            const K shortDuration[]={K::SearchAny,K::SearchShortLabel,K::SearchMediumLabel,K::SearchLongLabel};
            out+=i18n::get(lang,row==1 ? shortDuration[f.duration] : value(f,row));
        }
        return out.empty() ? i18n::get(lang,K::SearchRelevance) : out;
    }
    void beginFilters(yt::search::Filters current) { draft=current; draft.normalize(); filterRow=0; filterOpen=true; }
    bool filterInput(Input& in) {
        if (in.hit(Input::B)) { filterOpen=false; return false; }
        if (in.hit(Input::UP)) filterRow=filterRow>=4 ? 3 : std::max(0,filterRow-1);
        if (in.hit(Input::DOWN)) filterRow=std::min(4,filterRow+1);
        bool left=in.hit(Input::LEFT), right=in.hit(Input::RIGHT), a=in.hit(Input::A);
        if (filterRow<4) {
            if (left) draft.change(filterRow,-1);
            if (right || a) draft.change(filterRow,1);
        } else {
            if (left || right) filterRow=filterRow==4 ? 5 : 4;
            if (a) { filters=filterRow==5 ? yt::search::Filters{} : draft; filterOpen=false; return true; }
        }
        if (in.hit(Input::X)) draft={};
        return false;
    }
    void update(gfx::Gfx& g,const std::string& query,const std::vector<std::string>& recent,i18n::Lang lang,bool active) {
        const char* language=i18n::code(lang);
        bool changed=active!=lastActive || query!=lastQuery || lastLanguage!=language;
        if (changed) {
            lastActive=active; lastQuery=query; lastLanguage=language; remote.clear();
            if (worker.thread) worker.select(active ? query : "",language);
        }
        refreshInstant(active);
        selected=std::clamp(selected,0,std::max(0,listCount()-1));
        if (listCount()==0) listFocus=false;
        changed=worker.poll(remote) || changed;
        float width=ui::narrow ? ui::W-200 : ui::W-910;
        changed=changed || fontRevision!=g.fontRevision || listWidth!=width || cachedLanguage!=lang;
        if (!changed) return;
        fontRevision=g.fontRevision; listWidth=width; cachedLanguage=lang;
        entries.clear();
        if (active) for (const auto& text:remote) entries.push_back({text,{},false});
        for (const auto& text:recent) {
            if (std::none_of(entries.begin(),entries.end(),[&](const Entry& e) { return e.text==text; })) entries.push_back({text,{},true});
        }
        for (auto& e:entries) e.shown=gfx::ellipsize(g,ui::F_BODY,e.text,width-(e.recent ? 126 : 36));
        heading=gfx::ellipsize(g,ui::F_H2,i18n::get(lang,remote.empty() ? K::RecentSearches : K::SearchSuggestions),width);
        selected=std::clamp(selected,0,std::max(0,int(entries.size())-1));
        if (entries.empty()) listFocus=false;
    }
    std::string keyboardInput(Input& in,std::string& query,const char* const* keys) {
        std::string chosen;
        if (listFocus) {
            if (in.hit(Input::UP)) selected=std::max(0,selected-1);
            if (in.hit(Input::DOWN)) selected=std::min(std::max(0,listCount()-1),selected+1);
            if (in.hit(Input::LEFT)) listFocus=false;
            if (in.hit(Input::A)) chosen=choose();
        } else {
            if (in.hit(Input::UP) && keyRow>0) { if (keyRow==4) keyCol=keyCol*3+1; --keyRow; }
            if (in.hit(Input::DOWN) && keyRow<4) { ++keyRow; if (keyRow==4) keyCol=std::min(2,keyCol/4); }
            int cols=keyRow<4 ? 10 : 3;
            if (in.hit(Input::LEFT) && keyCol>0) --keyCol;
            if (in.hit(Input::RIGHT)) {
                if (keyCol+1<cols) ++keyCol;
                else if (listCount()>0) { listFocus=true; selected=0; }
            }
            if (in.hit(Input::A)) {
                if (keyRow<4) {
                    const char* row=keys[keyRow]; int ci=0; size_t i=0;
                    while (row[i]) { size_t start=i; gfx::utf8(row,i); if (ci++==keyCol) { textinput::insert(query,std::string(row+start,i-start)); break; } }
                } else if (keyCol==0) textinput::insert(query," ");
                else if (keyCol==1) textinput::backspace(query);
                else chosen=query;
            }
        }
        if (in.hit(Input::X)) textinput::backspace(query);
        if (in.hit(Input::Y)) textinput::insert(query," ");
        if (in.hit(Input::START)) chosen=query;
        return chosen;
    }
    void draw(gfx::Gfx& g,Thumbs& thumbs,Worker& thumbsWorker,uint64_t frame,const std::string& query,const char* const* keys,i18n::Lang lang,i18n::Lang keyboard,bool music,bool railFocus,double t) {
        auto tr=[&](K key) { return i18n::get(lang,key); };
        gfx::rect(g,0,0,ui::W,ui::H,ui::alpha(ui::BG,0.55f));
        gfx::textBox(g,ui::F_BIG,tr(K::Search),ui::X0,40,ui::W-200,ui::TEXT);
        if (!music) hint(g,ui::W-250,52,"LB",XG,tr(K::SearchFilters));
        float fx=ui::X0, fy=112, fw=ui::W-200;
        gfx::rect(g,fx,fy,fw,60,ui::SURFACE2,30);
        icon(g,1,fx+34,fy+30,ui::MUTED,ui::SURFACE2);
        const float textX=fx+62, width=fw-90, caretWidth=3, caretGap=3, caretReserve=8;
        if (fieldQuery!=query || fieldWidth!=width || fieldFontRevision!=g.fontRevision) {
            fieldQuery=query; fieldWidth=width; fieldFontRevision=g.fontRevision;
            // Editing appends at the end: scroll the beginning away rather than hide the new text.
            size_t first=0;
            fieldText=query;
            while ((fieldAdvance=gfx::textWidth(g,ui::F_KEY,fieldText))>width-caretReserve && first<query.size()) {
                gfx::utf8(query,first);
                fieldText=query.substr(first);
            }
        }
        const bool rtl=g.rtlText || gfx::visualLine(g,fieldText,ui::F_KEY).rtl;
        if (query.empty()) gfx::textBox(g,ui::F_KEY,gfx::ellipsize(g,ui::F_KEY,tr(music ? K::MusicSearch : K::SearchPrompt),width),textX,fy+17,width,ui::FAINT);
        else gfx::textBox(g,ui::F_KEY,fieldText,textX+(rtl ? caretReserve : 0),fy+17,width-caretReserve,ui::TEXT);
        float caretX=rtl ? textX+width-caretWidth : textX;
        if (!query.empty()) caretX=rtl ? textX+width-fieldAdvance-caretGap-caretWidth : textX+fieldAdvance+caretGap;
        if (std::fmod(t,1.0)<0.55) gfx::rect(g,caretX,fy+16,caretWidth,28,ui::A1,1.5f);
        const float kx=ui::X0, ky=200, kw=58, kh=54, kg=8;
        for (int rr=0;rr<4;++rr) {
            const char* row=keys[rr]; size_t i=0; int c=0;
            while (row[i]) {
                size_t start=i; gfx::utf8(row,i); std::string ch(row+start,i-start);
                bool focus=!listFocus && !railFocus && keyRow==rr && keyCol==c;
                float x=kx+c*(kw+kg), y=ky+rr*(kh+kg);
                gfx::rect(g,x,y,kw,kh,focus ? ui::TEXT : ui::SURFACE2,14);
                gfx::text(g,ui::F_KEY,ch,x+kw/2,y+15,focus ? ui::INK : ui::TEXT,1); ++c;
            }
        }
        const K acts[]={K::Space,K::Delete,K::Search}; float aw=(652-16)/3.f;
        for (int c=0;c<3;++c) {
            bool focus=!listFocus && !railFocus && keyRow==4 && keyCol==c;
            float x=kx+c*(aw+kg), y=ky+4*(kh+kg);
            gfx::rect(g,x,y,aw,kh,focus ? ui::TEXT : c==2 ? ui::A1 : ui::SURFACE2,14);
            gfx::text(g,ui::F_BODY,tr(acts[c]),x+aw/2,y+16,focus ? ui::INK : ui::TEXT,1);
        }
        float rx=ui::narrow ? ui::X0 : 846, top=ui::narrow ? 536 : 198;
        gfx::textBox(g,ui::F_H2,heading,rx,top,listWidth,ui::TEXT);
        const int rows=suggestionRows();
        int visible=ui::narrow ? 1 : instantShown.empty() ? 8 : suggestionsWithInstant;
        int first=listFocus && selected<rows ? std::max(0,selected-visible+1) : 0;
        float rowHeight=ui::large ? 49 : 45;
        for (int i=first;i<std::min(first+visible,rows);++i) {
            const auto& entry=entries[i]; bool focus=listFocus && !railFocus && i==selected;
            float y=top+40+(i-first)*rowHeight;
            gfx::rect(g,rx,y,listWidth,rowHeight-5,focus ? ui::TEXT : ui::SURFACE2,16);
            gfx::textBox(g,ui::F_BODY,entry.shown,rx+16,y+9,listWidth-(entry.recent ? 126 : 36),focus ? ui::INK : ui::TEXT);
            if (entry.recent) gfx::textBox(g,ui::F_TINY,tr(K::SearchRecentTag),rx+listWidth-104,y+12,92,focus ? ui::INK : ui::MUTED);
        }
        if (entries.empty() && instantShown.empty()) gfx::textBox(g,ui::F_SMALL,gfx::ellipsize(g,ui::F_SMALL,tr(K::RecentEmpty),listWidth),rx,top+40,listWidth,ui::FAINT);
        if (!instantShown.empty()) {  // resultados enquanto digita: miniatura, título e canal; A abre o vídeo
            const float ry=top+40+std::min(visible,std::max(0,rows))*rowHeight+8, rowH=62, thumbW=96, thumbH=54;
            gfx::textBox(g,ui::F_SMALL,tr(K::Results),rx,ry,listWidth,ui::MUTED);
            for (size_t i=0;i<instantShown.size();++i) {
                const Video& v=instantShown[i]; const bool focus=listFocus && !railFocus && selected==rows+int(i);
                const float y=ry+26+float(i)*rowH;
                gfx::rect(g,rx,y,listWidth,rowH-6,focus ? ui::TEXT : ui::SURFACE2,16);
                artwork(g,thumbs,thumbsWorker,v.id,frame,rx+8,y+(rowH-6-thumbH)/2,thumbW,thumbH,false,false,instantDirect);
                const float tx=rx+8+thumbW+12, tw=listWidth-thumbW-36;
                gfx::textBox(g,ui::F_SMALL,gfx::ellipsize(g,ui::F_SMALL,v.title,tw),tx,y+8,tw,focus ? ui::INK : ui::TEXT);
                std::string meta=v.channel; if (!v.views.empty()) meta+=(meta.empty() ? "" : "  \xC2\xB7  ")+v.views;
                gfx::textBox(g,ui::F_TINY,gfx::ellipsize(g,ui::F_TINY,meta,tw),tx,y+8+g.fonts[ui::F_SMALL].lineH+4,tw,focus ? ui::INK : ui::MUTED);
            }
        }
        float hx=hint(g,ui::X0,ui::H-40,"A",XA,tr(listFocus ? K::Search : K::Type));
        hx=hint(g,hx,ui::H-40,"X",XX,tr(K::Delete));
        hx=hint(g,hx,ui::H-40,"Menu",XG,tr(K::Search));
        hx=hint(g,hx,ui::H-40,"B",XB,tr(K::Back));
        hint(g,ui::X0,ui::H-82,"RB",XG,tr(i18n::keyboardToggleLabel(keyboard)));  // diz para onde o RB leva, em qualquer idioma
    }
    void drawFilters(gfx::Gfx& g,i18n::Lang lang) {
        auto tr=[&](K key) { return i18n::get(lang,key); };
        gfx::rect(g,0,0,ui::W,720,{0,0,0,0.88f});
        float w=std::min(860.f,ui::W-160), x=(ui::W-w)/2;
        gfx::rect(g,x,54,w,612,ui::SURFACE,28);
        gfx::textBox(g,ui::F_BIG,tr(K::SearchFilters),x+32,80,w-64,ui::TEXT);
        const K labels[]={K::SearchType,K::SearchDuration,K::SearchDate,K::SearchOrder};
        for (int row=0;row<4;++row) {
            float y=146+row*86; bool focus=filterRow==row, disabled=draft.disabled(row);
            gfx::rect(g,x+26,y,w-52,78,focus ? ui::TEXT : ui::SURFACE2,15);
            gfx::Color color=focus ? ui::INK : disabled ? ui::FAINT : ui::TEXT;
            gfx::textBox(g,ui::F_CHAN,tr(labels[row]),x+46,y+8,w-92,color);
            gfx::textBox(g,ui::F_KEY,tr(value(draft,row)),x+46,y+38,w-92,color);
        }
        float bw=(w-66)/2;
        for (int i=0;i<2;++i) {
            bool focus=filterRow==4+i; float bx=x+26+i*(bw+14);
            gfx::rect(g,bx,504,bw,62,focus ? ui::TEXT : ui::SURFACE2,20);
            gfx::textBox(g,ui::F_KEY,tr(i ? K::SearchClear : K::SearchApply),bx+20,523,bw-40,focus ? ui::INK : ui::TEXT);
        }
        float hx=hint(g,x+32,610,tr(K::BtnVertical),XG,tr(K::ChooseRow));
        hx=hint(g,hx,610,tr(K::BtnHorizontal),XG,tr(K::ChangeValue));
        if (filterRow>=4) hx=hint(g,hx,610,"A",XA,tr(filterRow==5 ? K::SearchClear : K::SearchApply));
        hint(g,hx,610,"B",XB,tr(K::Back));
    }
};
