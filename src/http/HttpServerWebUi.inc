std::string HttpServer::renderIndexPage() {
    static const std::string html = R"HTML(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta http-equiv="X-UA-Compatible" content="IE=edge">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>DVBStreamer5</title>
<style>
html{font-size:14px}
body{font-family:Arial,Helvetica,sans-serif;background:#0f1218;color:#EEE;margin:0;padding:0;min-height:100vh}
body:before{content:'';position:fixed;inset:0;background:radial-gradient(circle at top left,rgba(40,160,255,.18),transparent 28%),radial-gradient(circle at top right,rgba(120,90,255,.15),transparent 22%),linear-gradient(180deg,#10131a 0%,#090c12 100%);pointer-events:none;z-index:-1}
header{position:fixed;top:0;left:0;right:0;z-index:100000;overflow:visible;display:flex;align-items:center;justify-content:space-between;padding:8px 10px;background:rgba(19,23,31,.98);backdrop-filter:blur(10px);border-bottom:1px solid rgba(255,255,255,.06);gap:12px;flex-wrap:wrap;box-sizing:border-box;box-shadow:0 8px 24px rgba(0,0,0,.22)}
.header-left{display:flex;align-items:center;gap:14px;min-width:0;flex:1 1 auto}
.header-title-block{flex:0 0 auto;min-width:0}
.header-left .title{font-size:1.05rem;font-weight:700;letter-spacing:.02em;color:#fff;white-space:nowrap}
.header-title-block .server-name{display:block;margin-top:3px;color:#7dd1ff;font-size:.78rem;font-weight:600;line-height:1.15;white-space:nowrap}
.header-uptime{margin-top:2px;font-size:.68rem;color:#9aa3b1;white-space:nowrap}
.header-uptime #programUptime{color:#b6f7c2;font-variant-numeric:tabular-nums;font-weight:600}
.elapsed-clock{font-variant-numeric:tabular-nums;color:#7dd1ff;font-weight:600}
.subscriber-elapsed{color:#b6f7c2}
.header-monitor{display:flex;align-items:center;gap:8px;min-width:0}
.header-monitor-group{display:flex;flex-direction:column;align-items:stretch;justify-content:center;gap:3px;min-width:94px}
.header-monitor .metric,.header-monitor .status{display:flex;align-items:center;justify-content:space-between;gap:8px;padding:4px 7px;background:rgba(255,255,255,.04);border:1px solid rgba(255,255,255,.08);border-radius:8px;color:#d1d9ed;font-size:.74rem;line-height:1.05;white-space:nowrap}
.header-monitor strong{color:#fff;font-size:.74rem}
.header-monitor .metric span{color:#7dd1ff;font-weight:700}
.header-monitor .status span{color:#fff;font-weight:700}
.system-load-list{display:grid;gap:12px;margin-top:12px}
.system-load-item{border:1px solid rgba(255,255,255,.08);background:rgba(255,255,255,.03);border-radius:12px;padding:12px;min-width:0}
.system-load-item-title{display:flex;align-items:center;justify-content:space-between;gap:8px;font-weight:600;font-size:.85rem}
.system-load-item-title span{overflow-wrap:anywhere}
.system-load-item-title>.system-load-graph-option{margin-left:auto}
.system-load-value{color:#7dd1ff;white-space:nowrap;font-variant-numeric:tabular-nums}
.system-load-bar{height:7px;border-radius:10px;margin-top:9px;background:rgba(255,255,255,.1);overflow:hidden}
.system-load-bar-fill{height:100%;background:#28a6ed;border-radius:inherit;transition:width .3s}
.system-load-detail{margin-top:6px;font-size:.72rem;color:#a5b4c7}
.system-load-charts-toolbar{display:flex;align-items:center;flex-wrap:wrap;gap:12px;margin:8px 0}
.system-load-graph-option{display:inline-flex;align-items:center;gap:6px;color:#bcd1e3;font-size:.76rem;cursor:pointer;white-space:nowrap}
.system-load-graph-option input{accent-color:#28a6ed}
.system-load-graph{width:100%;height:154px;display:block;margin-top:9px;border:1px solid rgba(255,255,255,.06);background:rgba(4,12,25,.2);border-radius:8px}
.system-load-graph-note{font-size:.68rem;color:#9caac0;margin-top:5px}
.system-load-chart-legend{font-size:.68rem;color:#aac8e3;margin-top:3px}
.load-breakdown{margin:9px 0;display:grid;grid-template-columns:repeat(auto-fill,minmax(100px,1fr));gap:6px;max-height:220px;overflow:auto}
.load-chip{border:1px solid rgba(255,255,255,.12);border-radius:7px;padding:6px 7px;background:rgba(255,255,255,.045);font-size:.71rem;min-width:0}
.load-chip-name{color:#b7c5d6;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.load-chip-value{font-size:.84rem;font-weight:700;font-variant-numeric:tabular-nums;margin-top:2px}
.load-chip-meter{height:4px;background:rgba(255,255,255,.08);border-radius:5px;margin-top:5px;overflow:hidden}
.load-chip-meter>span{display:block;height:100%;border-radius:5px}
.load-breakdown-heading{font-weight:600;font-size:.74rem;margin:10px 0 3px;color:#c7dbef}
.load-legend{display:flex;flex-wrap:wrap;gap:12px;font-size:.68rem;color:#afc0d4;margin:6px 0}
.load-legend i{display:inline-block;width:9px;height:9px;border-radius:50%;margin-right:5px}
.load-app-info{margin-top:8px;font-size:.73rem;color:#d5b8ff}
.load-series-legend{display:flex;flex-wrap:wrap;gap:6px 10px;align-items:center;margin-top:8px;max-height:112px;overflow:auto;padding:4px 2px}
.load-series-legend label{display:inline-flex;align-items:center;gap:4px;font-size:.7rem;color:#c1cede;cursor:pointer;white-space:nowrap}
.load-series-legend input{margin:0;width:13px;height:13px;accent-color:#7dd1ff;cursor:pointer}
.load-series-dot{width:9px;height:9px;display:inline-block;border-radius:50%;flex:none}
.load-series-legend label:has(input:not(:checked)){opacity:.45}
.system-menu-item.logout-button{border-top:1px solid rgba(255,255,255,.1);margin-top:4px;color:#ffcbcb}
.header-right{display:flex;align-items:center;gap:8px;flex-wrap:wrap}

/* V535: instant search is a view-only filter (no stream API calls). */
.header-tile-search{position:absolute;left:50%;top:50%;transform:translate(-50%,-50%);display:flex;align-items:center;gap:7px;width:clamp(220px,23vw,360px);height:34px;padding:0 8px;box-sizing:border-box;border:1px solid rgba(125,209,255,.28);border-radius:10px;background:rgba(255,255,255,.07);color:#abcfe8;z-index:1}
.header-tile-search:focus-within{border-color:#59b7ff;box-shadow:0 0 0 2px rgba(55,164,255,.15)}
.header-tile-search-icon{font-size:19px;line-height:1;flex:none}
.header-tile-search input{flex:1 1 auto;min-width:0;width:100%;border:0;outline:0;background:transparent;color:#fff;font:inherit;font-size:12px;padding:6px 0;box-shadow:none}
.header-tile-search input::placeholder{color:#a7b5c6;opacity:1}
.header-tile-search input::-webkit-search-cancel-button{display:none}
.header-tile-search-clear{display:inline-flex;align-items:center;justify-content:center;flex:none;padding:0;border:0;border-radius:50%;width:22px;height:22px;background:rgba(255,255,255,.13);color:#fff;font:700 18px/1 Arial,sans-serif;cursor:pointer}
.header-tile-search-clear:hover{background:rgba(255,255,255,.25)}
.header-tile-search-clear[hidden]{display:none}
#tiles :is(.tile,.input-subgroup,.dvb-card-group,.non-dvb-tile-group)[hidden]{display:none!important}
#tileSearchEmpty{padding:26px 14px;text-align:center;color:#aabbd0;font-size:.92rem}
#tileSearchEmpty[hidden]{display:none}
html[data-dashboard-theme="light"] .header-tile-search{background:#f1f6fd;border-color:#bdd2e8;color:#426789}
html[data-dashboard-theme="light"] .header-tile-search input{color:#203b55}
html[data-dashboard-theme="light"] .header-tile-search input::placeholder{color:#627991}
html[data-dashboard-theme="light"] .header-tile-search-clear{background:#dce8f5;color:#244663}
html[data-dashboard-theme="light"] .header-tile-search-clear:hover{background:#c8dff4}
html[data-dashboard-theme="light"] #tileSearchEmpty{color:#506980}
@media(max-width:1500px){.header-tile-search{position:static;transform:none;order:3;flex:1 1 100%;width:min(100%,460px);max-width:460px;margin:0 auto}}
@media(max-width:690px){.header-tile-search{max-width:none;width:100%}}

.restart-button{border-color:rgba(255,184,77,.28);color:#ffe0a3;background:rgba(255,184,77,.1)}
.restart-button:hover{background:rgba(255,184,77,.2);border-color:rgba(255,184,77,.38)}
.restart-button:disabled{opacity:.65;cursor:wait}
.system-menu{position:relative;z-index:100001}
.system-menu summary{list-style:none;display:flex;align-items:center;gap:8px}
.system-menu summary::-webkit-details-marker{display:none}
.system-menu summary:after{content:'';width:0;height:0;border-left:4px solid transparent;border-right:4px solid transparent;border-top:5px solid currentColor;opacity:.8}
.system-menu[open] summary{background:rgba(255,255,255,.1);border-color:rgba(255,255,255,.24)}
.system-menu-list{position:absolute;left:50%;right:auto;transform:translateX(-50%);top:calc(100% + 6px);z-index:100001;min-width:178px;padding:6px;background:#121825;border:1px solid rgba(255,255,255,.12);border-radius:10px;box-shadow:0 18px 42px rgba(0,0,0,.28)}
.system-menu-item{display:block;width:100%;padding:8px 10px;border:0;border-radius:7px;background:transparent;color:#e7edf8;text-align:left;font-size:.82rem;cursor:pointer}
.system-menu-item:hover{background:rgba(255,255,255,.08)}
.system-menu-item.restart-button{color:#ffe0a3;background:transparent;border:0}
.system-menu-item.restart-button:hover{background:rgba(255,184,77,.12)}
.button-primary{padding:8px 14px;border:none;border-radius:999px;color:#FFF;background:#1f8bff;cursor:pointer;font-size:0.88rem;transition:background .2s ease,color .2s ease,box-shadow .2s ease,opacity .2s ease}
.button-secondary{padding:7px 12px;border:1px solid rgba(255,255,255,.14);border-radius:999px;color:#EEE;background:rgba(255,255,255,.05);cursor:pointer;font-size:0.82rem;transition:background .2s ease,border-color .2s ease}
.button-primary:hover{background:#0f7ce7}
.button-primary.save-clean{background:rgba(255,255,255,.08);color:#9aa3b1;box-shadow:inset 0 0 0 1px rgba(255,255,255,.12)}
.button-primary.save-clean:hover{background:rgba(255,255,255,.08)}
.button-primary.save-dirty{background:#ffbd4a;color:#161b25;box-shadow:0 0 0 2px rgba(255,189,74,.18)}
.button-primary.save-dirty:hover{background:#ffc968}
.button-secondary:hover{background:rgba(255,255,255,.1);border-color:rgba(255,255,255,.24)}
.button-danger{padding:7px 10px;border:1px solid rgba(239,68,68,.35);border-radius:999px;color:#ffc4c7;background:rgba(239,68,68,.10);cursor:pointer;font-size:.78rem}.button-danger:hover{background:rgba(239,68,68,.20)}
.container{padding:calc(var(--header-height,58px) + 10px) 12px 12px;width:100%;max-width:none;margin:0;box-sizing:border-box}
/* Tile columns follow available viewport width, not a fixed dashboard width. */
.tile-grid{display:grid;width:100%;min-width:0;grid-template-columns:repeat(auto-fill,minmax(min(100%,210px),1fr));gap:12px;justify-content:stretch}
#tiles.tile-grid.grouped-tiles{display:flex;flex-direction:column;align-items:stretch;gap:12px}
.restart-schedule-grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px;margin:14px 0}
.restart-schedule-dropdown{position:relative;min-width:0;border:1px solid rgba(125,209,255,.22);border-radius:10px;padding:8px 9px;background:rgba(255,255,255,.035)}
.restart-schedule-dropdown>summary{list-style:none;cursor:pointer;color:#ecf3ff;outline-offset:4px}
.restart-schedule-dropdown>summary::-webkit-details-marker{display:none}
.restart-schedule-dropdown>summary:after{content:"▾";float:right;color:#7dd1ff}
.restart-schedule-dropdown[open]>summary:after{content:"▴"}
.restart-schedule-dropdown small{display:block;font-size:10px;color:#9aaaba;margin-top:4px}
.restart-schedule-options{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:5px;margin-top:10px}
.restart-schedule-options.hours{grid-template-columns:repeat(8,minmax(0,1fr))}
.restart-schedule-options label{display:flex;align-items:center;justify-content:center;gap:3px;padding:5px 2px;border-radius:7px;background:rgba(255,255,255,.045);cursor:pointer;font-size:11px;white-space:nowrap}
.restart-schedule-options label:has(input:checked){background:rgba(23,194,97,.16);color:#bdf8cb}
.restart-schedule-options input{accent-color:#17c261;margin:0}
.restart-schedule-minute{display:grid;gap:5px;margin:12px 0;color:#d9e8f9}
.restart-schedule-minute input{width:110px;max-width:100%;padding:9px;border-radius:8px}
.restart-schedule-note{color:#9aaaba;font-size:11px;line-height:1.5}
@media(max-width:560px){.restart-schedule-grid{grid-template-columns:1fr}}
.dvb-card-group,.non-dvb-tile-group{width:100%;box-sizing:border-box;border:1px solid rgba(87,156,218,.22);border-radius:13px;background:rgba(18,27,40,.67);padding:0;min-width:0}
.dvb-card-group>summary{list-style:none;display:flex;align-items:center;gap:9px;padding:11px 14px;cursor:pointer;color:#e3efff;user-select:none;min-width:0}
.dvb-card-group>summary::-webkit-details-marker{display:none}
.dvb-card-group>summary:before{content:'▸';font-size:1rem;color:#7dd1ff;flex:none}
.dvb-card-group[open]>summary:before{content:'▾'}
.dvb-card-group>summary:hover{background:rgba(57,145,227,.07)}
.dvb-card-title{font-weight:700;font-size:.86rem;flex:1 1 auto;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;text-align:left}
.dvb-card-edit-title{
  font:inherit;font-weight:700;color:inherit;border:0;background:transparent;
  padding:3px 5px;border-radius:5px;cursor:pointer;
}
.dvb-card-edit-title:hover{background:rgba(72,163,250,.14);color:#7dd1ff}
.dvb-card-edit-title:focus-visible{outline:2px solid #5ebcff;outline-offset:2px}
.terrestrial-mux-choices{display:grid;gap:7px;margin-top:10px}
.terrestrial-mux-choices button{text-align:left;white-space:normal}

.dvb-card-device{display:none}
.dvb-card-status{margin-left:auto;flex:none;display:flex;align-items:center;gap:12px;min-width:0;white-space:nowrap}
.dvb-card-meters{display:flex;align-items:center;gap:6px;min-width:0;max-width:48vw;overflow-x:auto;scrollbar-width:thin}
.dvb-card-fe{display:inline-flex;align-items:center;gap:4px;flex:none;padding:2px 5px;border:1px solid rgba(125,209,255,.15);border-radius:6px;background:rgba(125,209,255,.04);font-size:.69rem;font-variant-numeric:tabular-nums}
.dvb-card-fe-name{color:#9cb7d4}
.dvb-card-meter{position:relative;display:inline-flex;align-items:center;justify-content:center;flex:none;width:65px;height:15px;border-radius:999px;overflow:hidden;background:rgba(255,255,255,.09);box-shadow:inset 0 0 0 1px rgba(255,255,255,.12)}
.dvb-card-meter-fill{position:absolute;inset:0 auto 0 0;width:0;border-radius:inherit;transition:width .25s ease,background .25s ease;opacity:.9}
.dvb-card-meter-label{position:relative;z-index:1;color:#fff;font-size:9px;font-weight:800;line-height:15px;text-shadow:0 1px 2px rgba(0,0,0,.95);white-space:nowrap;font-variant-numeric:tabular-nums}
.dvb-card-count{flex:none;color:#9fe7b3;font-size:.72rem;font-variant-numeric:tabular-nums}
.dvb-card-tiles{padding:10px 12px 12px;border-top:1px solid rgba(255,255,255,.07)}
.dvb-transponder-groups,.network-subnet-list{display:flex;flex-direction:column;gap:9px;min-width:0}
.input-subgroup{width:100%;min-width:0;box-sizing:border-box;border:1px solid rgba(125,209,255,.17);border-radius:10px;background:rgba(11,20,33,.42);overflow:hidden}
.input-subgroup>summary{list-style:none;cursor:pointer;display:flex;align-items:center;gap:9px;padding:9px 11px;color:#d8e9f9;user-select:none;min-width:0}
.input-subgroup>summary::-webkit-details-marker{display:none}
.input-subgroup>summary:before{content:'▸';color:#7dd1ff;flex:none;font-size:.87rem}
.input-subgroup[open]>summary:before{content:'▾'}
.input-subgroup>summary:hover{background:rgba(57,145,227,.08)}
.input-subgroup .dvb-card-meters{flex:none;max-width:48vw}
@media(max-width:700px){.input-subgroup>summary{flex-wrap:wrap}.input-subgroup-title{flex-basis:100%}.input-subgroup .dvb-card-meters{max-width:100%}}
.input-subgroup-title{font-size:.78rem;font-weight:700;min-width:0;flex:1 1 auto;overflow-wrap:anywhere;text-align:left}
.input-subgroup-title[data-tp-scan-title]{cursor:pointer;border-radius:5px;text-decoration:underline;text-decoration-style:dotted;text-underline-offset:4px}
.input-subgroup-title[data-tp-scan-title]:hover{color:#79cfff;text-decoration-style:solid}
.input-subgroup-title[data-tp-scan-title]:focus-visible{outline:2px solid #5dbdff;outline-offset:3px}
.input-subgroup-title[data-tp-scan-title][aria-disabled="true"]{opacity:.6;cursor:progress}
.input-subgroup-count{font-size:.72rem;flex:none;color:#9fe7b3;font-variant-numeric:tabular-nums}

/* V549: like Server Cluster — only the TP name edits; the centered arrow,
   meters, count and blank summary toggle the DVB transponder spoiler. */
.input-subgroup.tp-edit-subgroup>summary{padding:5px 10px;display:grid;grid-template-columns:minmax(0,1fr) 56px minmax(0,1fr);align-items:center;gap:8px;min-height:52px;cursor:pointer}
.input-subgroup.tp-edit-subgroup>summary:before{display:none!important}
.tp-edit-row{box-sizing:border-box;display:inline-flex;align-items:center;justify-self:start;min-width:0;max-width:100%;min-height:40px;padding:6px 8px;border:0;border-radius:7px;background:transparent;color:inherit;text-align:left;font:inherit;cursor:pointer}
.tp-edit-row:hover{background:rgba(72,163,250,.14);color:#8cddff}
.tp-edit-row:focus-visible{outline:2px solid #5ebcff;outline-offset:2px}
.tp-edit-row .input-subgroup-title{flex:0 1 auto;min-width:0;text-decoration:none!important;cursor:inherit}
.tp-spoiler-space{grid-column:2;display:flex;align-items:center;justify-content:center;justify-self:center;align-self:center;width:52px;min-height:40px;color:#7dd1ff;pointer-events:none;user-select:none}
.tp-spoiler-space:after{content:"▼";font-size:26px;line-height:1;display:block}
.tp-edit-subgroup[open] .tp-spoiler-space:after{content:"▲"}
.tp-spoiler-status{grid-column:3;display:flex;align-items:center;justify-content:flex-end;gap:8px;flex-wrap:wrap;min-width:0;min-height:40px}
.tp-spoiler-status .dvb-card-meters{flex:0 1 auto;min-width:0;max-width:100%}
.tp-scan-context{border:1px solid rgba(96,184,246,.28);border-radius:10px;padding:10px 12px;margin:0 0 12px;background:rgba(79,152,217,.09)}
.tp-scan-context label{display:block;font-size:12px;font-weight:700;margin-bottom:6px}
.tp-scan-context select{width:100%;padding:8px;border-radius:7px;color:inherit;background:rgba(43,65,86,.25);border:1px solid rgba(141,195,239,.27);font-size:12px}
.tp-scan-context small{display:block;margin-top:7px;opacity:.8}
html[data-dashboard-theme="light"] .tp-edit-row:hover{color:#165c94;background:#e9f4ff}
html[data-dashboard-theme="light"] .tp-scan-context{background:#eef7ff}
html[data-dashboard-theme="light"] .tp-scan-context select{background:#fff;color:#1d364e}
@media(max-width:700px){.input-subgroup.tp-edit-subgroup>summary{grid-template-columns:minmax(0,1fr) 42px minmax(0,1fr);gap:4px;padding:6px}.tp-edit-row{padding:6px 4px}.tp-spoiler-space{width:40px}.tp-spoiler-status{gap:5px}.tp-spoiler-status .dvb-card-meters{max-width:100%}}

.input-subgroup-tiles{padding:10px;border-top:1px solid rgba(255,255,255,.07)}
.non-dvb-tile-group{border-color:rgba(255,255,255,.09);padding:10px 12px 12px}
.non-dvb-tile-heading{color:#c2d3e6;margin:0 0 9px;font-size:.84rem;font-weight:700}
@media(max-width:700px){.dvb-card-group>summary{flex-wrap:wrap;gap:6px 9px}.dvb-card-title{flex:1 1 calc(100% - 26px);white-space:normal;overflow-wrap:anywhere}.dvb-card-status{width:calc(100% - 19px);margin-left:19px;gap:8px;justify-content:space-between}.dvb-card-meters{max-width:68%;overflow-x:auto}.dvb-card-tiles,.non-dvb-tile-group{padding:9px}}
.tile{position:relative;background:rgba(22,27,37,.94);padding:8px 10px 8px 16px;border-radius:18px;border:1px solid rgba(255,255,255,.06);display:flex;flex-direction:column;gap:4px;height:252px;min-height:252px;width:100%;max-width:none;box-sizing:border-box;box-shadow:0 18px 42px rgba(0,0,0,.14);transition:transform .2s ease,border-color .2s ease;font-size:11px;overflow:hidden}
.tile:before{content:'';position:absolute;left:0;top:12px;bottom:12px;width:4px;border-radius:999px;background:linear-gradient(180deg,#3fc8ff,#1d69ff)}
.tile:hover{transform:translateY(-1px);border-color:rgba(31,136,255,.3)}
.tile.active{border-color:#17c261}
.tile.error{border-color:#fb5f5f}
.tile .top{display:flex;align-items:flex-start;justify-content:space-between;gap:4px;padding-right:64px;min-height:27px;min-width:0;overflow:hidden}
.tile .top>div{min-width:0;max-width:100%;overflow:hidden}
/* V331: the tile uptime sits next to ONLINE/BACKUP/OFFLINE, with no
   absolute position in the channel-name row (also on mobile). */
.tile .top>.tile-heading{flex:1 1 auto;max-width:100%}
.tile .tile-uptime{position:static;display:inline-block;flex:0 0 auto;max-width:none;transform:none;font-size:9px;font-weight:700;line-height:12px;font-variant-numeric:tabular-nums;white-space:nowrap;text-align:left;color:#9fe7b3;pointer-events:none}
.tile .tile-uptime.offline{color:#788697}
.tile .tile-actions{position:absolute;top:8px;right:8px;display:flex;align-items:center;gap:5px;z-index:2}
.tile .delete-button{display:inline-flex;align-items:center;justify-content:center;position:static;width:18px;height:18px;padding:0;border:0;border-radius:50%;background:#d9363e;color:#fff;font-family:Arial,Helvetica,sans-serif;font-size:15px;font-weight:700;line-height:1;cursor:pointer;box-shadow:0 3px 8px rgba(0,0,0,.24)}
.tile .delete-button:hover{background:#f0444d;transform:scale(1.08)}
.tile .title{font-size:11px;font-weight:700;line-height:1.2;color:#fff;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.tile .badge{position:static;transform:none;padding:2px 5px;background:rgba(20,161,255,.14);color:#7dd1ff;border-radius:999px;font-size:9px;line-height:12px;text-transform:uppercase;letter-spacing:.06em;white-space:nowrap}
.tile .dvb-meters{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:5px;width:100%}
.tile .dvb-meters.placeholder{visibility:hidden}
.tile .dvb-meter{position:relative;height:13px;overflow:hidden;border-radius:999px;background:rgba(255,255,255,.07);box-shadow:inset 0 0 0 1px rgba(255,255,255,.08)}
.tile .dvb-meter-fill{position:absolute;left:0;top:0;bottom:0;width:0%;border-radius:inherit;transition:width .25s ease,background .25s ease;opacity:.9}
.tile .dvb-meter-label{position:relative;z-index:1;display:flex;align-items:center;justify-content:center;height:100%;font-size:8px;font-weight:800;line-height:13px;color:#fff;text-shadow:0 1px 2px rgba(0,0,0,.9);letter-spacing:.02em;white-space:nowrap}
.tile .status-line{display:flex;align-items:center;gap:5px;min-width:0;margin-top:2px;line-height:12px}.tile .status-pill{flex:0 0 auto;padding:1px 5px;background:rgba(255,255,255,.06);color:#c9d2e4;border-radius:999px;font-size:9px;text-transform:uppercase;letter-spacing:.06em}.tile .runtime-status{min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;color:#9ca8bb;font-size:9px}.tile .runtime-status.running-dot{display:inline-block;flex:0 0 auto;width:9px;height:9px;min-width:9px;border-radius:50%;background:#22c55e;box-shadow:0 0 0 2px rgba(34,197,94,.18);overflow:visible}
.tile .status-pill.active{background:rgba(23,194,97,.15);color:#b6f7c2}
.tile .status-pill.stopped{background:rgba(255,95,95,.14);color:#ffb3b3}
.tile .decode-pill{display:inline-flex;align-items:center;justify-content:center;min-width:64px;padding:1px 5px;border-radius:999px;font-size:8px;font-weight:800;line-height:10px;letter-spacing:.035em;white-space:nowrap}
.tile .info-row.decode-row strong{font-size:9px;line-height:10px}
.tile .decode-pill.clear{background:rgba(23,194,97,.18);color:#bdf8cb;box-shadow:inset 0 0 0 1px rgba(23,194,97,.28)}
/* V504: detected clear PES is positive evidence, but not verified playback.
   Use a softer mint than green "DECODE: OK"; do not merge their semantics. */
.tile .decode-pill.pes{background:rgba(74,222,128,.17);color:#dbffe5;box-shadow:inset 0 0 0 1px rgba(74,222,128,.30)}
.tile .decode-pill.scrambled{background:rgba(255,95,95,.18);color:#ffc2c2;box-shadow:inset 0 0 0 1px rgba(255,95,95,.3)}
.tile .decode-pill.waiting{background:rgba(255,184,77,.16);color:#ffe0a3;box-shadow:inset 0 0 0 1px rgba(255,184,77,.24)}
.tile .decode-pill.offline{background:rgba(255,255,255,.07);color:#aeb7c8;box-shadow:inset 0 0 0 1px rgba(255,255,255,.1)}
.tile .info{display:grid;grid-template-columns:1fr;gap:3px;font-size:11px;color:#b3b8c6}
.tile .info-row{display:flex;justify-content:space-between;gap:8px;align-items:center;min-width:0;overflow:hidden}
.tile .info-row strong{color:#fff;font-size:11px;flex:0 0 auto;max-width:46%;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.tile .info-row span{flex:1 1 0;min-width:0;max-width:none;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;text-align:right}
.tile .info-row.placeholder{visibility:hidden}
.tile .controls{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:6px;margin-top:0}
.tile .controls button{padding:5px 8px;border:none;border-radius:10px;background:rgba(255,255,255,.06);color:#EEE;font-size:9px;cursor:pointer;transition:background .2s ease,transform .08s ease,box-shadow .2s ease}
.tile .controls button:hover{background:rgba(255,255,255,.12)}
.tile .controls button:active{transform:translateY(1px) scale(.98)}
.tile .controls .start-button{background:rgba(23,194,97,.18);color:#bdf8cb;box-shadow:inset 0 0 0 1px rgba(23,194,97,.26)}
.tile .controls .start-button:hover{background:rgba(23,194,97,.28)}
.tile .controls .stop-button{background:rgba(255,95,95,.18);color:#ffc2c2;box-shadow:inset 0 0 0 1px rgba(255,95,95,.28)}
.tile .controls .stop-button:hover{background:rgba(255,95,95,.28)}
.tile .controls .copy-button.copied{background:rgba(23,194,97,.38);color:#fff;box-shadow:0 0 0 2px rgba(23,194,97,.28)}
.tile .controls .copy-button.copy-error{background:rgba(255,184,77,.24);color:#ffe0a3;box-shadow:0 0 0 2px rgba(255,184,77,.22)}
.tile .controls .quality-button{background:rgba(57,189,248,.14);color:#bdefff;box-shadow:inset 0 0 0 1px rgba(57,189,248,.2)}
.tile .controls .quality-button:hover{background:rgba(57,189,248,.24)}
.modal{position:fixed;top:var(--header-height,58px);left:0;right:0;bottom:0;background:rgba(8,10,15,.78);display:none;align-items:flex-start;justify-content:center;padding:12px;overflow:auto;z-index:20;box-sizing:border-box}
.modal.quality-open,.modal.stream-open{top:var(--header-height,58px);height:auto;align-items:flex-start;overflow:auto;padding-top:12px}
.modal.active{display:flex}
.modal-content{position:relative;background:rgba(11,15,22,.985);padding:18px 18px;border-radius:22px;width:min(520px,100%);max-height:calc(100vh - var(--header-height,58px) - 24px);overflow:auto;box-shadow:0 28px 70px rgba(0,0,0,.24);border:1px solid rgba(255,255,255,.08);box-sizing:border-box;margin:0 auto}
.modal-close{display:inline-flex;align-items:center;justify-content:center;position:absolute;top:8px;right:8px;width:20px;height:20px;padding:0;border:0;border-radius:50%;background:#d9363e;color:#fff;font-family:Arial,Helvetica,sans-serif;font-size:16px;font-weight:700;line-height:1;cursor:pointer;z-index:20;box-shadow:0 2px 7px rgba(0,0,0,.28)}
.modal-close:hover{background:#f0444d;transform:scale(1.08)}
.modal-content.stream-modal{width:min(1120px,100%);max-height:calc(100% - 12px);margin:0 auto;padding:16px 16px 14px}
.stream-modal h2{margin-bottom:10px}
.stream-modal .form-grid{grid-template-columns:repeat(12,minmax(0,1fr));gap:8px 10px}
.stream-modal .form-grid>.form-row:not(.full){grid-column:span 6}
.stream-modal .form-row{gap:5px;min-width:0}
.stream-modal .form-row input,.stream-modal .form-row select{max-width:none;box-sizing:border-box}
.stream-modal .row-inline.compact-row{grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:8px;width:100%;align-items:end}
.stream-modal .input-main-row{grid-template-columns:minmax(320px,1.7fr) minmax(150px,.7fr) minmax(150px,.7fr);align-items:end}
.stream-modal .modal-actions{position:sticky;bottom:-14px;z-index:8;margin:12px -16px -14px;padding:10px 16px;background:linear-gradient(180deg,rgba(11,15,22,.2),rgba(11,15,22,.99) 28%);border-top:1px solid rgba(255,255,255,.07)}
.edit-section{width:100%;box-sizing:border-box;padding:10px;border:1px solid rgba(255,255,255,.075);border-radius:11px;background:rgba(255,255,255,.025)}
.edit-section+.edit-section{margin-top:2px}
.edit-section-head{display:flex;align-items:center;justify-content:space-between;gap:8px;margin:0 0 8px;color:#eef4ff;font-size:.82rem;font-weight:800}
.edit-section-head small{font-size:.64rem;font-weight:500;color:#748096}
.stream-modal details.edit-collapsible{display:block}
.stream-modal details.edit-collapsible[style*="display: none"],.stream-modal details.edit-collapsible[style*="display:none"]{display:none}
.stream-modal details.edit-collapsible>summary{list-style:none;cursor:pointer;user-select:none;outline-offset:4px;margin-bottom:0;padding:2px 2px}
.stream-modal details.edit-collapsible>summary::-webkit-details-marker{display:none}
.stream-modal details.edit-collapsible>summary:after{content:'▸';order:-1;color:#7dd1ff;font-size:.9rem;line-height:1;transition:transform .15s ease}
.stream-modal details.edit-collapsible[open]>summary:after{transform:rotate(90deg)}
.stream-modal details.edit-collapsible[open]>summary{margin-bottom:9px}
.stream-modal details.edit-collapsible>.edit-collapse-body{min-width:0}
.stream-modal details.edit-collapsible>summary:hover{color:#7dd1ff}
.stream-modal details.edit-collapsible>summary:focus-visible{outline:2px solid #7dd1ff;border-radius:5px}
.stream-modal details.edit-collapsible>summary span{flex:1}
.edit-field{display:flex;flex-direction:column;gap:3px;min-width:0}
.edit-field-title{font-size:.72rem;font-weight:700;color:#cbd5e5;line-height:1.15}
.field-help{display:block;min-height:1.05em;width:100%;margin:0 0 2px;color:#778397;font-size:.61rem;line-height:1.2;font-weight:400;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.edit-field input,.edit-field select{width:100%!important;max-width:none!important}
.edit-toggle{display:flex;flex-direction:column;justify-content:flex-end;gap:3px;min-width:0}
.edit-toggle .checkbox-inline{margin:0!important;min-height:32px}
.edit-inline-note{display:block;width:100%;font-size:.62rem;color:#7f8ba0;line-height:1.2;margin-top:5px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.stream-video-grid{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:8px}
.stream-video-grid.secondary{grid-template-columns:repeat(6,minmax(0,1fr));margin-top:8px}
.stream-modal .transcode-quick-grid{grid-template-columns:repeat(3,minmax(0,1fr));margin-top:8px}
.stream-modal .transcode-audio-grid{grid-template-columns:repeat(3,minmax(0,1fr));margin-top:8px}
.stream-modal .transcode-advanced-grid{grid-template-columns:repeat(5,minmax(0,1fr))}
.stream-modal .transcode-legacy-grid{grid-template-columns:repeat(2,minmax(0,1fr))}
.transcode-section-caption{font-size:.7rem;font-weight:700;color:#91acd0;margin:10px 0 6px}
.stream-modal .transcode-options{padding:10px}
.stream-modal .transcode-legacy-options{border-top:1px solid rgba(255,255,255,.09);padding:9px 0 0}
.stream-modal .transcode-legacy-note{white-space:normal;line-height:1.4;margin:0 0 8px;max-width:900px}
.stream-modal .transcode-legacy-grid :is(input,select):disabled{opacity:.55;cursor:not-allowed}
@media(max-width:920px){.stream-modal .transcode-advanced-grid{grid-template-columns:repeat(3,minmax(0,1fr))}}
@media(max-width:680px){.stream-modal .transcode-quick-grid,.stream-modal .transcode-audio-grid,.stream-modal .transcode-advanced-grid{grid-template-columns:repeat(2,minmax(0,1fr))}}
@media(max-width:460px){.stream-modal .transcode-quick-grid,.stream-modal .transcode-audio-grid,.stream-modal .transcode-advanced-grid,.stream-modal .transcode-legacy-grid{grid-template-columns:1fr}}
.epg-hover-tooltip{position:fixed;z-index:100050;visibility:hidden;opacity:0;pointer-events:none;box-sizing:border-box;width:min(360px,calc(100vw - 24px));max-height:min(60vh,340px);overflow:hidden;padding:12px 14px;background:rgba(13,20,33,.98);border:1px solid rgba(90,186,248,.34);border-radius:12px;box-shadow:0 18px 42px rgba(0,0,0,.55);color:#e7f1ff;font-size:.75rem;line-height:1.4;transition:opacity .12s ease}
.epg-hover-tooltip.visible{visibility:visible;opacity:1}
.epg-hover-tooltip .epg-hover-heading{font-size:.85rem;font-weight:700;color:#fff;margin-bottom:7px;overflow-wrap:anywhere}
.epg-hover-tooltip .epg-hover-event{padding:6px 0;border-top:1px solid rgba(255,255,255,.08)}
.epg-hover-tooltip .epg-hover-label{color:#79cfff;font-size:.68rem;font-weight:700;margin-bottom:2px}
.epg-hover-tooltip .epg-hover-value{color:#eef5ff;overflow-wrap:anywhere}
.epg-hover-tooltip .epg-hover-desc{color:#a1afc3;font-size:.67rem;margin-top:3px;overflow-wrap:anywhere;display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;overflow:hidden}
/* WISI EPG: per-channel Now/Next on hover, without expanding tile height. */
/* V588: native-like tile clipboard menu and safe preview dialog. */
.tile-clipboard-menu{position:fixed;z-index:100070;min-width:205px;max-width:min(320px,calc(100vw - 20px));padding:5px;background:#132238;color:#eaf4ff;border:1px solid #4b7097;border-radius:10px;box-shadow:0 12px 34px rgba(0,0,0,.50)}
.tile-clipboard-menu button{display:block;width:100%;padding:9px 11px;text-align:left;background:none;color:inherit;border:0;border-radius:6px;cursor:pointer;font:inherit;font-size:.78rem}
.tile-clipboard-menu button:hover,.tile-clipboard-menu button:focus-visible{background:rgba(55,146,225,.22);outline:0}
.tile-clipboard-input{box-sizing:border-box;width:100%;min-height:110px;max-height:210px;resize:vertical;overflow:auto;font:11px ui-monospace,monospace;border-radius:8px;padding:9px}
.tile-clipboard-warnings{max-height:150px;overflow:auto;color:#d7b980;font-size:.73rem;line-height:1.5;white-space:pre-wrap;overflow-wrap:anywhere}
html[data-dashboard-theme="light"] .tile-clipboard-menu{background:#fff;color:#1b3550;border-color:#91b4d3;box-shadow:0 15px 35px rgba(30,65,95,.18)}
.epg-hover-tooltip.wisi-epg-tooltip{width:min(420px,calc(100vw - 24px));
  max-height:min(78vh,560px);overflow:hidden}
.wisi-epg-hover-channel{padding:6px 0;border-top:1px solid rgba(255,255,255,.10)}
.wisi-epg-hover-channel>strong{display:block;color:#8dd4ff;font-size:.75rem;
  overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.wisi-epg-hover-line{font-size:.71rem;margin-top:3px;overflow-wrap:anywhere}
.wisi-epg-hover-line>span{color:#9ab1c7;margin-right:6px}
.wisi-epg-hover-extra{border-top:1px solid rgba(255,255,255,.08);
  padding-top:6px;color:#9ab1c7;font-size:.7rem}
@media(hover:none){.epg-hover-tooltip{display:none!important}}
.modal-content.epg-modal{width:min(760px,100%)}
.epg-headline{display:flex;gap:8px;align-items:center;flex-wrap:wrap;margin:-4px 0 10px;color:#8290a5;font-size:.7rem}
.epg-list{display:grid;gap:6px;max-height:68vh;overflow:auto}
.epg-event{display:grid;grid-template-columns:105px minmax(0,1fr);gap:10px;padding:8px 10px;border:1px solid rgba(255,255,255,.07);border-radius:9px;background:rgba(255,255,255,.025)}
.epg-event.current{border-color:rgba(57,189,248,.35);background:rgba(57,189,248,.07)}
.epg-time{font-size:.7rem;color:#8dd9ff;white-space:nowrap}
.epg-title{font-size:.78rem;color:#eef4ff;font-weight:700}
.epg-description{margin-top:3px;color:#8995a8;font-size:.68rem;line-height:1.3}
.epg-empty{padding:20px;text-align:center;color:#8995a8;font-size:.75rem}
@media(max-width:920px){.stream-modal .input-main-row{grid-template-columns:1fr 1fr}.stream-modal .input-main-row>.form-row:first-child{grid-column:1/-1}.stream-video-grid,.stream-video-grid.secondary{grid-template-columns:repeat(3,minmax(0,1fr))}}
@media(max-width:680px){.modal-content.stream-modal{width:100%;padding:12px}.stream-modal .form-grid>.form-row:not(.full){grid-column:1/-1}.stream-modal .input-main-row,.stream-video-grid,.stream-video-grid.secondary{grid-template-columns:1fr 1fr}.stream-modal .modal-actions{margin-left:-12px;margin-right:-12px}.field-help{font-size:.64rem}}
@media(max-width:460px){.stream-modal .input-main-row,.stream-video-grid,.stream-video-grid.secondary{grid-template-columns:1fr}}
.modal-content.quality-modal{width:min(1240px,100%);background:rgba(9,13,20,.99);max-height:calc(100% - 12px);margin:0 auto}
.modal-content.network-modal{width:min(620px,100%)}
.modal-content.subscriber-modal{width:min(1280px,100%);max-height:98%}
.modal-content h2{margin-top:0;font-size:1.25rem;margin-bottom:14px;color:#fff}
.quality-head{display:flex;justify-content:space-between;gap:12px;align-items:flex-start;flex-wrap:wrap;margin-bottom:10px}
.quality-title{display:flex;flex-direction:column;gap:4px}
.quality-title small{color:#9aa3b1}
.quality-toolbar{display:flex;justify-content:flex-end;align-items:flex-start;gap:8px;flex-wrap:wrap}
.period-tabs{display:flex;gap:6px;flex-wrap:wrap}
.period-tabs button{padding:6px 8px;border:1px solid rgba(255,255,255,.1);background:rgba(255,255,255,.05);color:#d7deec;border-radius:8px;cursor:pointer;font-size:.72rem}
.period-tabs button.active{background:#1f8bff;color:#fff;border-color:#1f8bff}
.quality-refresh,.quality-output-select{display:flex;align-items:center;gap:6px;color:#9aa3b1;font-size:.72rem;white-space:nowrap}
.quality-refresh select,.quality-output-select select{padding:6px 8px;border:1px solid rgba(255,255,255,.1);background:#121825;color:#d7deec;border-radius:8px;font-size:.72rem}
.quality-output-select select{min-width:260px;max-width:min(420px,70vw)}
.quality-charts{display:grid;gap:14px}
.quality-output-chart{display:grid;gap:6px}
.quality-output-chart-head{display:flex;align-items:center;justify-content:space-between;gap:12px;padding:0 4px;color:#cfd8ea;font-size:.82rem}
.quality-output-chart-head strong{color:#eef4ff;font-size:.88rem}
.quality-output-chart-head span{color:#8f9bad;overflow-wrap:anywhere;text-align:right}
.quality-board{position:relative;border:1px solid rgba(255,255,255,.1);background:#0f1622;border-radius:10px;padding:10px 10px 8px}
.quality-board canvas{display:block;width:100%;height:320px;cursor:copy}
.quality-legend{display:grid;grid-template-columns:1fr auto auto auto auto;gap:8px 18px;align-items:center;margin:10px 0 0;color:#cfd8ea;font-size:.78rem}
.quality-legend .legend-head{color:#8f9bad;font-weight:700;text-align:right}
.quality-legend .legend-name{display:flex;align-items:center;gap:6px;min-width:0}
.quality-legend span{white-space:nowrap}
.quality-dot{width:9px;height:9px;border-radius:50%;display:inline-block}
.quality-ok{background:#17c261}.quality-warn{background:#ffbd4a}.quality-error{background:#ff5f5f}.quality-offline{background:#7c879b}
.quality-line{width:10px;height:10px;border-radius:2px;display:inline-block;box-shadow:0 0 0 1px rgba(255,255,255,.18)}
.quality-input{background:#26ef46}.quality-output{background:#36a3ff}.quality-input-cc{background:#ff9f1a}.quality-output-cc{background:#ff4f9a}
.quality-decode{display:grid;gap:5px;margin:8px 0 10px;padding:8px 10px;background:rgba(255,255,255,.045);border:1px solid rgba(255,255,255,.07);border-radius:8px;color:#cfd8ea;font-size:.78rem;line-height:1.35}
.quality-decode strong{color:#fff}
.quality-details{margin-top:10px}
.quality-stats{display:grid;grid-template-columns:minmax(240px,1fr) 52px repeat(4,70px);gap:4px 10px;align-items:center;color:#cfd8ea;font-size:.78rem}
.quality-stats .metric-name{display:flex;align-items:center;gap:6px;min-width:0;overflow-wrap:anywhere}
.quality-stats .unit,.quality-stats .value,.quality-stats .head{text-align:right}
.quality-stats .head{color:#8f9bad;font-weight:700}
.quality-card{background:rgba(255,255,255,.045);border:1px solid rgba(255,255,255,.07);border-radius:8px;padding:8px;color:#cfd8ea;font-size:.78rem}
.quality-card strong{display:block;color:#fff;margin-bottom:4px}
.quality-errors{margin-top:10px;max-height:150px;overflow:auto;border-top:1px solid rgba(255,255,255,.08);padding-top:8px;color:#cfd8ea;font-size:.78rem}
.quality-errors div{display:flex;gap:8px;padding:3px 0}
.quality-empty{padding:30px;text-align:center;color:#9aa3b1}
.quality-copy{color:#7dd1ff;font-size:.78rem;min-height:18px;margin-top:-4px}
@media (max-width:760px){.quality-toolbar{justify-content:flex-start}.quality-board canvas{height:260px}.quality-legend{grid-template-columns:1fr 48px repeat(4,56px);overflow-x:auto}.quality-stats{grid-template-columns:minmax(190px,1fr) 48px repeat(4,56px);overflow-x:auto}}
.form-grid{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.form-grid.full{grid-template-columns:1fr}
.form-row.full{grid-column:1/-1}
.form-row{display:flex;flex-direction:column;gap:8px;align-items:flex-start}
.form-row label{font-size:.78rem;color:#9aa3b1}
.form-row input,.form-row select{width:100%;max-width:210px;padding:7px 9px;background:#121825;border:1px solid rgba(255,255,255,.08);border-radius:8px;color:#EEE;font-size:.8rem}
.form-row input.compact,.form-row select.compact{max-width:150px}
.input-main-row{display:grid;grid-template-columns:minmax(260px,1fr) minmax(150px,190px) minmax(130px,150px);gap:8px;width:100%;align-items:end}
.input-main-row input,.input-main-row select{box-sizing:border-box;max-width:none}
.input-main-row .form-row{min-width:0}
.row-inline{display:grid;grid-template-columns:1fr 1fr;gap:12px}
.row-inline.compact-row input{width:100%;padding:7px 9px}
.output-list{display:grid;gap:8px;width:100%}
.output-row{display:grid;grid-template-columns:minmax(105px,1.05fr) minmax(86px,.75fr) minmax(110px,1fr) 74px minmax(125px,1fr) 30px;gap:6px;align-items:end;padding:8px;background:rgba(255,255,255,.035);border:1px solid rgba(255,255,255,.07);border-radius:8px}
.output-row .form-row{gap:5px}
.output-row input,.output-row select{box-sizing:border-box;max-width:none}
.output-row .remove-output{width:30px;height:30px;padding:0;border:0;border-radius:8px;background:rgba(255,95,95,.18);color:#ffc2c2;cursor:pointer}
.output-row .remove-output:disabled{opacity:.35;cursor:not-allowed}
@media (max-width:760px){.output-row{grid-template-columns:1fr 1fr}.output-row .remove-output{align-self:end}}
.backup-source{display:grid;grid-template-columns:140px minmax(220px,1fr);gap:8px;width:100%}
.backup-source input,.backup-source select{box-sizing:border-box;max-width:none}
.backup-file-row{grid-column:1/-1;display:flex;align-items:center;gap:10px;min-height:32px}
.backup-file-row input{padding:0;background:transparent;border:0;color:#cfd8ea}
.backup-file-row span{color:#7dd1ff;font-size:.78rem;overflow-wrap:anywhere}
.backup-library{grid-column:1/-1;position:relative;width:100%}
.backup-library-button{width:100%;padding:8px 10px;border:1px solid rgba(255,255,255,.1);border-radius:8px;background:#121825;color:#e7edf8;text-align:left;cursor:pointer}
.backup-library-menu{display:none;position:absolute;left:0;right:0;top:calc(100% + 4px);z-index:10020;max-height:230px;overflow:auto;padding:5px;background:#121825;border:1px solid rgba(255,255,255,.14);border-radius:9px;box-shadow:0 16px 34px rgba(0,0,0,.4)}
.backup-library.open .backup-library-menu{display:block}
.backup-library-item{display:grid;grid-template-columns:minmax(0,1fr) 26px;gap:6px;align-items:center;padding:3px}
.backup-library-select{min-width:0;padding:7px 8px;border:0;border-radius:6px;background:transparent;color:#e7edf8;text-align:left;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;cursor:pointer}
.backup-library-select:hover{background:rgba(255,255,255,.08)}
.backup-library-delete{width:26px;height:26px;padding:0;border:0;border-radius:50%;background:#d9363e;color:#fff;font-size:15px;line-height:26px;cursor:pointer}
.backup-library-delete:hover{background:#f0444d}
.backup-library-empty{padding:9px;color:#9aa3b1;font-size:.78rem}
@media (max-width:760px){.input-main-row{grid-template-columns:1fr}.backup-source{grid-template-columns:1fr}.backup-file-row{flex-direction:column;align-items:flex-start}}
.form-row-inline small-field input{width:calc(100% - 8px)}
.form-row .checkbox-inline{display:flex;align-items:center;gap:10px;margin-top:8px}
.form-row .checkbox-inline input{width:16px;height:16px}
.modal-actions{display:flex;justify-content:flex-end;gap:10px;margin-top:16px}
.modal-actions button{min-width:100px;padding:8px 12px}
.about-list{display:grid;gap:10px;margin:4px 0 0}
.about-row{display:grid;grid-template-columns:120px 1fr;gap:12px;padding:9px 0;border-bottom:1px solid rgba(255,255,255,.08);font-size:.9rem}
.about-row:last-child{border-bottom:none}
.about-row strong{color:#9aa3b1;font-weight:600}
.about-row span,.about-row a{color:#fff;text-decoration:none;overflow-wrap:anywhere}
.about-row a:hover{color:#7dd1ff}
.about-donate{align-items:start}
.about-donate-content{display:grid;grid-template-columns:148px minmax(0,1fr);gap:12px;align-items:center}
.about-qr{width:148px;height:148px;display:block;background:#fff;border-radius:8px;padding:8px;box-sizing:border-box}
.about-donate-wallet{display:flex;flex-direction:column;gap:6px;min-width:0}
.about-donate-wallet-label{font-size:.82rem;font-weight:700;color:#9aa3b1}
.about-donate-address{font-family:monospace;font-size:.82rem;line-height:1.45}
@media (max-width:560px){.about-donate-content{grid-template-columns:1fr}.about-qr{width:132px;height:132px}}
.network-table{width:100%;border-collapse:collapse;color:#d7deec;font-size:.85rem}
.network-table th,.network-table td{padding:9px 6px;text-align:right;border-bottom:1px solid rgba(255,255,255,.08)}
.network-table th:first-child,.network-table td:first-child{text-align:left}
.network-table th{color:#9aa3b1;font-weight:600}
.network-empty{padding:22px 0;text-align:center;color:#9aa3b1}
.subscriber-list{display:grid;gap:8px;min-width:1120px}
.subscriber-row{display:grid;grid-template-columns:minmax(190px,1.8fr) minmax(180px,1fr) minmax(180px,1fr) minmax(120px,auto) 86px minmax(250px,1.4fr) 34px;gap:6px;align-items:center}
.subscriber-row input{width:100%;box-sizing:border-box;padding:7px 8px;background:#121825;border:1px solid rgba(255,255,255,.08);border-radius:8px;color:#EEE;font-size:.78rem}
.subscriber-row .remove-subscriber{width:30px;height:30px;padding:0;border:0;border-radius:8px;background:rgba(255,95,95,.18);color:#ffc2c2;cursor:pointer}
.subscriber-head{display:grid;grid-template-columns:minmax(190px,1.8fr) minmax(180px,1fr) minmax(180px,1fr) minmax(120px,auto) 86px minmax(250px,1.4fr) 34px;gap:6px;color:#9aa3b1;font-size:.72rem;margin-bottom:4px;min-width:1120px}
.subscriber-streams{grid-column:1/-1;display:flex;gap:5px;flex-wrap:wrap;padding:4px 0 8px 4px;border-bottom:1px solid rgba(255,255,255,.08)}
.subscriber-streams label{display:flex;align-items:center;gap:4px;color:#cfd8ea;font-size:.72rem}
.subscriber-stream-picker{position:relative;min-width:0}
.subscriber-stream-picker summary{display:inline-flex;align-items:center;gap:6px;padding:6px 9px;border:1px solid rgba(255,255,255,.1);border-radius:8px;background:rgba(255,255,255,.05);color:#d7deec;font-size:.76rem;cursor:pointer;list-style:none}
.subscriber-stream-picker summary::-webkit-details-marker{display:none}
.subscriber-stream-picker summary:after{content:'▾';color:#9aa3b1}
.subscriber-stream-options{position:absolute;left:0;right:auto;top:calc(100% + 4px);z-index:30;display:grid;gap:5px;min-width:180px;margin-top:0;padding:8px;background:#121825;border:1px solid rgba(255,255,255,.1);border-radius:8px;box-shadow:0 14px 30px rgba(0,0,0,.28)}
.subscriber-stream-options label{display:flex;align-items:center;justify-content:flex-start;gap:8px;width:100%;color:#cfd8ea;font-size:.76rem;text-align:left;white-space:nowrap;cursor:pointer}
.subscriber-stream-options input[type="checkbox"]{flex:0 0 15px;width:15px;height:15px;margin:0}
.subscriber-enabled{display:flex;align-items:center;justify-content:center;gap:4px;color:#b6f7c2;font-size:.72rem;white-space:nowrap}
.subscriber-enabled input{width:15px;height:15px}
.subscriber-session{display:flex;align-items:center;gap:6px;min-width:0;color:#9aa3b1;font-size:.72rem}
.subscriber-session span{min-width:0;overflow-wrap:anywhere}
.subscriber-session.active{color:#b6f7c2}
.reset-session{padding:5px 7px;border:1px solid rgba(255,184,77,.25);border-radius:7px;background:rgba(255,184,77,.12);color:#ffe0a3;cursor:pointer;font-size:.7rem}
.connection-monitor{margin-top:18px;padding-top:14px;border-top:1px solid rgba(255,255,255,.1)}
.connection-monitor-head{display:flex;align-items:center;justify-content:space-between;gap:10px;margin-bottom:8px}
.connection-monitor-head h3{margin:0;font-size:.9rem;color:#f3f6fb}
.connection-monitor-hint{color:#8f99aa;font-size:.7rem}
.unknown-connection-head,.unknown-connection-row{display:grid;grid-template-columns:minmax(150px,1fr) minmax(195px,1.5fr) 75px 70px 115px minmax(170px,auto);gap:8px;align-items:center;padding:8px 6px}
.unknown-connection-head{color:#8f99aa;font-size:.68rem}
.unknown-connection-row{border-top:1px solid rgba(255,255,255,.07);font-size:.76rem}
.unknown-connection-stream{color:#fff;font-weight:600}
.unknown-connection-actions{display:flex;justify-content:flex-end;gap:6px}
.unknown-connection-actions button,.blocked-ip-row button{padding:5px 8px;font-size:.7rem}
.block-client{border-color:rgba(255,95,95,.3);background:rgba(255,95,95,.13);color:#ffc2c2}
.blocked-ip-list{display:flex;align-items:center;gap:7px;flex-wrap:wrap;margin-top:10px}
.blocked-ip-label{color:#8f99aa;font-size:.72rem}
.blocked-ip-row{display:inline-flex;align-items:center;gap:6px;padding:4px 5px 4px 8px;border:1px solid rgba(255,95,95,.25);border-radius:8px;color:#ffc2c2;font-size:.72rem}

.modal.satellite-open{top:var(--header-height,58px);height:auto;align-items:flex-start;overflow:auto;padding-top:12px}
.modal-content.satellite-modal{width:min(920px,100%);max-height:calc(100% - 12px);margin:0 auto}
.sat-signal-panel{display:grid;grid-template-columns:repeat(2,minmax(0,1fr)) auto;gap:10px;align-items:center;margin-bottom:14px;padding:12px;background:rgba(31,139,255,.08);border:1px solid rgba(57,189,248,.18);border-radius:14px}
.sat-meter{display:grid;gap:5px}.sat-meter-head{display:flex;justify-content:space-between;gap:8px;color:#cfd8ea;font-size:.78rem}.sat-meter-head strong{color:#fff}.sat-bar{height:9px;background:rgba(255,255,255,.07);border-radius:999px;overflow:hidden}.sat-bar>span{display:block;height:100%;width:0;background:linear-gradient(90deg,#fb5f5f,#ffbd4a,#17c261);transition:width .25s ease}.sat-lock{padding:6px 9px;border-radius:999px;background:rgba(255,95,95,.14);color:#ffb3b3;font-size:.72rem;white-space:nowrap}.sat-lock.locked{background:rgba(23,194,97,.15);color:#b6f7c2}
.sat-form{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:9px}.sat-field{display:flex;flex-direction:column;gap:5px}.sat-field label{color:#9aa3b1;font-size:.72rem}.sat-field input,.sat-field select{width:100%;box-sizing:border-box;padding:8px 9px;background:#121825;border:1px solid rgba(255,255,255,.1);border-radius:8px;color:#eee}.sat-field.wide{grid-column:span 2}.sat-actions{display:flex;align-items:center;gap:8px;flex-wrap:wrap;margin:12px 0}.sat-scan-status{color:#9aa3b1;font-size:.78rem}.sat-services{max-height:320px;overflow:auto;border:1px solid rgba(255,255,255,.08);border-radius:12px}.sat-service-head,.sat-service-row{display:grid;grid-template-columns:34px minmax(170px,1.8fr) minmax(110px,1fr) 92px 72px 72px;gap:8px;align-items:center;padding:8px 10px}.sat-service-head{position:sticky;top:0;background:#121825;color:#9aa3b1;font-size:.7rem;z-index:1}.sat-service-row{border-top:1px solid rgba(255,255,255,.06);font-size:.78rem}.sat-service-row:hover{background:rgba(255,255,255,.035)}.sat-service-row input[type=checkbox]{width:16px;height:16px}.sat-service-name{color:#fff;font-weight:600;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.sat-service-provider{color:#c5cada;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.sat-access{display:inline-flex;align-items:center;justify-content:center;min-width:58px;padding:3px 7px;border-radius:999px;font-size:.68rem;font-weight:800;letter-spacing:.02em}.sat-access.fta{color:#8ff0b5;background:rgba(34,197,94,.14);border:1px solid rgba(34,197,94,.38)}.sat-access.ca{color:#ff9da5;background:rgba(239,68,68,.14);border:1px solid rgba(239,68,68,.38)}.sat-access.unknown{color:#ffd78a;background:rgba(245,158,11,.12);border:1px solid rgba(245,158,11,.34)}.sat-empty{padding:28px 12px;text-align:center;color:#9aa3b1}.sat-output{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:9px;margin-top:12px;padding-top:12px;border-top:1px solid rgba(255,255,255,.08)}
.cam-panel{margin:10px 0 4px;padding:10px 12px;border:1px solid rgba(168,85,247,.24);border-radius:12px;background:rgba(126,34,206,.07)}
.cam-head{display:flex;align-items:center;justify-content:space-between;gap:8px;margin-bottom:8px}.cam-head strong{color:#e9ddff}.cam-list{display:grid;gap:6px}.cam-row{display:grid;grid-template-columns:86px minmax(160px,1fr) auto;gap:8px;align-items:center;padding:7px 8px;border-radius:9px;background:rgba(255,255,255,.035);font-size:.75rem}.cam-row .cam-name{font-weight:800;color:#fff}.cam-device{min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;color:#aeb8ca}.cam-state{display:inline-flex;align-items:center;justify-content:center;padding:3px 7px;border-radius:999px;font-size:.66rem;font-weight:800;white-space:nowrap}.cam-state.card{color:#9ef3bd;background:rgba(34,197,94,.14);border:1px solid rgba(34,197,94,.4)}.cam-state.no-card{color:#ffb3b8;background:rgba(239,68,68,.13);border:1px solid rgba(239,68,68,.36)}.cam-state.busy{color:#a8dcff;background:rgba(56,189,248,.12);border:1px solid rgba(56,189,248,.32)}.cam-state.detected{color:#d7c9ff;background:rgba(168,85,247,.12);border:1px solid rgba(168,85,247,.32)}.cam-state.warn{color:#ffd88c;background:rgba(245,158,11,.12);border:1px solid rgba(245,158,11,.32)}.cam-controls{grid-column:1/-1;display:flex;align-items:center;gap:10px;flex-wrap:wrap;padding-top:4px;border-top:1px solid rgba(255,255,255,.06);font-size:.68rem;color:#aeb8ca}.cam-controls label{display:inline-flex;align-items:center;gap:4px;white-space:nowrap}.cam-controls input[type=number]{width:58px;padding:3px 5px;border-radius:6px;border:1px solid rgba(255,255,255,.14);background:#111723;color:#fff}.cam-controls select{max-width:210px;padding:3px 5px;border-radius:6px;border:1px solid rgba(255,255,255,.14);background:#111723;color:#fff}.cam-controls input[type=checkbox]{margin:0}.cam-controls button{padding:4px 8px;font-size:.68rem}.cam-activation-detail{min-width:160px;flex:1;color:#8f99aa;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.cam-empty{color:#8f99aa;font-size:.75rem;padding:5px 0}.cam-select{display:grid;grid-template-columns:minmax(150px,.8fr) minmax(230px,1.8fr);gap:8px;align-items:end;margin-top:8px}
@media (max-width:760px){.sat-signal-panel{grid-template-columns:1fr}.sat-form,.sat-output{grid-template-columns:repeat(2,minmax(0,1fr))}.cam-row{grid-template-columns:78px minmax(120px,1fr)}.cam-row .cam-state{grid-column:1/-1;justify-self:start}.cam-controls{gap:7px}.cam-activation-detail{flex-basis:100%}.cam-select{grid-template-columns:1fr}.sat-service-head,.sat-service-row{grid-template-columns:30px minmax(150px,1fr) 82px 62px}.sat-service-head>*:nth-child(3),.sat-service-head>*:nth-child(6),.sat-service-row>*:nth-child(3),.sat-service-row>*:nth-child(6){display:none}}
@media (max-width:480px){.sat-form,.sat-output{grid-template-columns:1fr}.sat-field.wide{grid-column:span 1}}.mpts-modal{width:min(980px,94vw);max-width:980px}
.mpts-toolbar{display:flex;align-items:center;justify-content:space-between;gap:10px;margin:8px 0 14px;flex-wrap:wrap}
.mpts-list{display:grid;gap:9px}.mpts-row{display:grid;grid-template-columns:minmax(150px,1.2fr) minmax(160px,1fr) 90px 110px auto;gap:8px;align-items:center;padding:10px 12px;border:1px solid rgba(255,255,255,.08);border-radius:11px;background:rgba(255,255,255,.035)}
.mpts-name{font-weight:800;color:#fff;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.mpts-endpoint{color:#aeb8ca;font-family:monospace;font-size:.75rem}.mpts-services{font-size:.73rem;color:#b9c4d6}.mpts-state{display:inline-flex;align-items:center;justify-content:center;padding:4px 8px;border-radius:999px;font-size:.69rem;font-weight:800;white-space:nowrap}.mpts-state.on{width:10px;height:10px;min-width:10px;padding:0;border-radius:50%;font-size:0;color:transparent;background:#22c55e;border:0;box-shadow:0 0 0 2px rgba(34,197,94,.18)}.mpts-state.off{color:#aeb8ca;background:rgba(148,163,184,.09);border:1px solid rgba(148,163,184,.24)}.mpts-actions{display:flex;gap:5px;justify-content:flex-end;flex-wrap:wrap}.mpts-actions button{padding:5px 8px;font-size:.7rem}
.mpts-service-picker{max-height:330px;overflow:auto;display:grid;gap:5px;padding:8px;border:1px solid rgba(255,255,255,.08);border-radius:10px;background:rgba(0,0,0,.12)}.mpts-service-row{display:grid;grid-template-columns:30px minmax(160px,1fr) 120px 90px;gap:8px;align-items:center;padding:6px 8px;border-radius:8px;background:rgba(255,255,255,.025);font-size:.75rem}.mpts-service-row input[type=number]{width:84px;padding:5px 6px}.mpts-runtime{color:#8f99aa;font-size:.68rem;white-space:nowrap}.mpts-runtime.ready{color:#8ee8b0}.mpts-empty{padding:18px;text-align:center;color:#8f99aa;border:1px dashed rgba(255,255,255,.12);border-radius:10px}.mpts-hint{font-size:.72rem;color:#8f99aa;line-height:1.45;margin:6px 0 12px}.mpts-advanced{margin-top:10px;border:1px solid rgba(255,255,255,.08);border-radius:10px;padding:8px 10px}.mpts-advanced summary{cursor:pointer;color:#b9c4d6;font-size:.75rem;font-weight:700}.mpts-advanced .form-grid{margin-top:9px}
@media(max-width:780px){.mpts-row{grid-template-columns:1fr 1fr}.mpts-actions{grid-column:1/-1;justify-content:flex-start}.mpts-service-row{grid-template-columns:28px minmax(130px,1fr) 94px}.mpts-service-row .mpts-runtime{grid-column:2/-1}.mpts-modal{width:96vw}}
.ui-toast-stack{position:fixed;right:18px;bottom:18px;z-index:30000;display:grid;gap:8px;width:min(520px,calc(100vw - 36px));pointer-events:none}
.ui-toast{position:relative;padding:11px 38px 11px 14px;border:1px solid rgba(255,95,95,.42);border-radius:9px;background:#2a1820;color:#ffd9dd;box-shadow:0 12px 30px rgba(0,0,0,.32);font-size:.82rem;line-height:1.4;pointer-events:auto;animation:ui-toast-in .16s ease-out}
.ui-toast.ok{border-color:rgba(23,194,97,.42);background:#14251d;color:#c8f7d7}
.ui-toast-close{display:inline-flex;align-items:center;justify-content:center;position:absolute;top:6px;right:6px;width:18px;height:18px;padding:0;border:0;border-radius:50%;background:#d9363e;color:#fff;font-family:Arial,Helvetica,sans-serif;font-size:14px;font-weight:700;line-height:1;cursor:pointer}
.ui-toast-close:hover{background:#f0444d;transform:scale(1.08)}
@keyframes ui-toast-in{from{opacity:0;transform:translateY(8px)}to{opacity:1;transform:translateY(0)}}


/* Embedded browser-preview UI */
.tvp-overlay { position:fixed;inset:0;z-index:210000;background:rgba(5,12,20,.86);display:flex;align-items:center;justify-content:center;padding:20px;box-sizing:border-box; }
.tvp-dialog { width:min(100%,1000px);max-height:95vh;overflow:auto;background:#111d2b;color:#f1f5fa;border:1px solid #43556a;border-radius:14px;box-shadow:0 24px 70px #0008;padding:16px;box-sizing:border-box;font:14px/1.45 system-ui,-apple-system,Segoe UI,sans-serif; }
.tvp-header { display:flex;align-items:center;gap:12px;justify-content:space-between;margin-bottom:12px; }
.tvp-title { font-size:19px;font-weight:600;margin:0;overflow-wrap:anywhere; }
.tvp-close { border:0;background:#273d53;color:#fff;border-radius:8px;width:36px;height:36px;cursor:pointer;font-size:27px;line-height:30px;flex:0 0 36px; }
.tvp-video { display:block;width:100%;max-height:65vh;aspect-ratio:16/9;object-fit:contain;background:#000;border-radius:8px; }
.tvp-status { margin:0;min-height:1.5em;color:#b8c7d9;overflow-wrap:anywhere; }.tvp-error { color:#ffb7aa; }
@media(max-width:650px) { .tvp-overlay{padding:4px}.tvp-dialog{padding:10px}.tvp-video{max-height:48vh} }


@keyframes ticker-preview-flow {
  from { transform:translateX(var(--ticker-preview-start, 380px)); }
  to { transform:translateX(-100%); }
}
#tickerOverlayModal #tickerPreviewText {
  display:inline-block;white-space:nowrap;min-width:max-content;will-change:transform;
}
/* V321: broadcast ticker follows the application dark/blue palette. */
#tickerOverlayModal{background:rgba(5,8,13,.86)!important;padding:8px!important}
#tickerOverlayModal>section{background:#10151e!important;color:#e7edf8!important;border:1px solid rgba(125,209,255,.22)!important;border-radius:16px!important;padding:12px!important;width:min(1000px,100%)!important;max-height:calc(100dvh - 16px)!important;box-shadow:0 25px 70px #000a!important;font-size:12px!important}
#tickerOverlayModal h2{font-size:17px!important;color:#f7faff;margin:0!important}
#tickerOverlayModal h3{font-size:12px!important;color:#bfe2ff;margin:9px 0 5px!important}
#tickerOverlayModal p{font-size:11px!important;line-height:1.35!important;margin:6px 0!important;color:#95a9bf}
#tickerOverlayModal input[type="text"],#tickerOverlayModal input[type="search"],#tickerOverlayModal input[type="number"],#tickerOverlayModal input[type="time"],#tickerOverlayModal textarea,#tickerOverlayModal select{background:#111923!important;color:#e7edf8!important;border:1px solid #34445b!important;border-radius:8px!important;padding:7px!important;box-sizing:border-box;min-width:0}
#tickerOverlayModal :is(input,select,textarea):focus-visible{outline:2px solid #7dd1ff;outline-offset:1px}
#tickerOverlayModal button{border-radius:8px!important;padding:6px 10px!important;border:1px solid rgba(125,209,255,.2)!important;background:rgba(255,255,255,.06)!important;color:#e7edf8!important;font-size:11px!important}
#tickerOverlayModal button:hover{background:rgba(31,139,255,.19)!important}
#tickerOverlayModal button.button-primary{background:#1f8bff!important;border-color:#1f8bff!important;color:#fff!important}
#tickerOverlayModal input[type="checkbox"],#tickerOverlayModal input[type="range"]{accent-color:#1f8bff}
#tickerOverlayModal #tickerPreview{background:#0c121b!important;border-color:#34445b!important;height:78px!important;margin-top:7px}
#tickerOverlayModal #tickerWindows{max-height:170px;overflow:auto}
#tickerOverlayModal .tickerInterval{background:rgba(255,255,255,.025)!important;border-color:rgba(125,209,255,.15)!important;padding:7px!important;margin:5px 0!important}
#tickerOverlayModal .ticker-channel-list{display:grid;grid-template-columns:repeat(auto-fill,minmax(160px,1fr));gap:4px;max-height:142px;overflow:auto;background:#0e151f;border:1px solid #34445b;border-radius:9px;padding:7px}
#tickerOverlayModal .ticker-channel-option{display:flex;align-items:center;gap:6px;min-width:0;border-radius:7px;padding:4px 6px;background:rgba(255,255,255,.025);cursor:pointer;font-size:11px}
#tickerOverlayModal .ticker-channel-option:has(input:checked){background:rgba(31,139,255,.17);color:#bfe5ff}
#tickerOverlayModal .ticker-channel-option span{white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#tickerOverlayModal .ticker-channel-option input{margin:0;flex:none}
#tickerOverlayModal .ticker-file-status{font-size:11px;color:#9ed6ff;margin-left:8px}
@media(max-width:600px){#tickerOverlayModal>section{padding:9px!important}#tickerOverlayModal #tickerWindows{max-height:130px}#tickerOverlayModal .ticker-channel-list{max-height:130px;grid-template-columns:repeat(auto-fill,minmax(135px,1fr))}}


/* V324: compact searchable checkbox picker inside ticker editor */
#tickerOverlayModal .ticker-channel-picker{position:relative;z-index:30;margin:8px 0}
#tickerOverlayModal .ticker-channel-toggle{display:flex!important;align-items:center;justify-content:space-between;gap:12px;width:100%;min-height:36px;border:1px solid #3c536d!important;background:#132337!important;color:#e7f4ff!important;text-align:left}
#tickerOverlayModal .ticker-channel-dropdown{position:absolute;left:0;top:calc(100% + 4px);width:min(445px,100%);z-index:100;box-sizing:border-box;padding:9px;border-radius:10px;border:1px solid #4b6886;background:#0d1826;box-shadow:0 18px 40px #000c}
#tickerOverlayModal .ticker-channel-dropdown[hidden]{display:none!important}
#tickerOverlayModal .ticker-channel-tools{display:flex;align-items:center;gap:7px;flex-wrap:wrap;margin-bottom:8px}
#tickerOverlayModal .ticker-channel-tools input{flex:1;min-width:140px}
#tickerOverlayModal .ticker-channel-list{display:flex!important;flex-direction:column;max-height:min(38vh,315px);overflow:auto;gap:3px}
#tickerOverlayModal .ticker-channel-option{display:flex!important;align-items:center;gap:5px;justify-content:space-between;padding:3px 5px!important}
#tickerOverlayModal .ticker-channel-check{display:flex;align-items:center;gap:7px;min-width:0;flex:1;cursor:pointer}
#tickerOverlayModal .ticker-channel-check span{min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#tickerOverlayModal .ticker-channel-edit{flex:none!important;padding:4px 6px!important;border-color:#365d80!important;color:#9bd9ff!important}
#tickerOverlayModal .ticker-picker-hint{margin:6px 0 0!important;color:#94afc9}
#tickerOverlayModal .ticker-current-template{display:flex;flex-direction:column;gap:3px;min-width:0;padding:6px 9px;background:#162439;border-radius:8px;font-size:11px;color:#9cbbd9}
#tickerOverlayModal .ticker-current-template strong{color:#e7f4ff;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
@media(max-width:600px){
#tickerOverlayModal .ticker-channel-dropdown{width:100%;max-height:55dvh;overflow:auto}
#tickerOverlayModal .ticker-channel-list{max-height:30dvh}
}


/* V324: compact accordion submenus in the main program Menu */
.system-menu-list{width:245px;min-width:225px;max-height:min(78vh,620px);overflow-y:auto;padding:7px}
.system-submenu{display:block;margin:2px 0;border:1px solid rgba(255,255,255,.06);border-radius:9px;background:rgba(255,255,255,.022)}
.system-menu .system-submenu>summary{list-style:none;display:flex;align-items:center;justify-content:space-between;gap:8px;padding:9px 10px;cursor:pointer;color:#cce5fc;font-size:.78rem;font-weight:700;background:transparent;border-radius:8px}
.system-menu .system-submenu>summary::-webkit-details-marker{display:none}
.system-menu .system-submenu>summary:after{content:'▸';display:inline-block;font-size:12px;color:#8ed0ff;transform:none;border:0;width:auto;height:auto;opacity:1}
.system-menu .system-submenu[open]>summary:after{transform:rotate(90deg)}
.system-menu .system-submenu[open]>summary{background:rgba(31,139,255,.1);color:#fff}
.system-menu .system-submenu>summary:hover{background:rgba(31,139,255,.14)}
.system-menu .system-submenu>summary:focus-visible{outline:2px solid #7dd1ff;outline-offset:-2px}
.system-submenu-list{display:grid;gap:2px;padding:3px 4px 7px;border-top:1px solid rgba(255,255,255,.06)}
.system-menu .system-submenu-list .system-menu-item{font-size:.74rem;padding:7px 10px;line-height:1.22;white-space:normal}
@media(max-width:560px){.system-menu-list{left:auto;right:0;transform:none;width:min(270px,calc(100vw - 20px));max-height:65dvh}}


/* V326 codec/track snapshot in the editable channel heading */
.stream-edit-heading{display:flex;align-items:baseline;gap:9px;flex-wrap:wrap;margin-bottom:8px!important}
.stream-edit-heading #streamEditChannelName{font-size:.95rem;color:#80cbff;font-weight:750;overflow-wrap:anywhere}
.stream-media-codec-status{display:flex;align-items:center;flex-wrap:wrap;gap:6px 15px;padding:8px 10px;margin:0 0 9px;border:1px solid rgba(125,209,255,.2);background:#111c2b;border-radius:9px;color:#aecce6;font-size:.7rem}
.stream-media-codec-status strong{color:#e6f3ff}
.stream-media-codec-status>div{min-width:200px;flex:1}
.stream-media-codec-status button{padding:4px 8px;flex:none}

/* V327: uniform settings-dialog rhythm and high-contrast option titles.
   Scopes deliberately exclude transport tiles, charts and global header. */
.modal-content{
  --settings-accent:#80cbff;
  --settings-gap:10px;
}
.modal-content :is(.form-row,.edit-field,.sat-field){min-width:0}
.modal-content :is(.form-row>label:not(.checkbox-inline),.edit-field-title,.sat-field>label,.about-donate-wallet-label){
  color:var(--settings-accent);font-weight:700;font-size:.76rem;line-height:1.3;
}
.modal-content :is(.form-grid,.row-inline,.sat-form,.sat-output){gap:var(--settings-gap)}
.modal-content :is(.form-row,.edit-field,.sat-field){gap:5px}
.modal-content :is(input:not([type="checkbox"]):not([type="radio"]):not([type="range"]),select,textarea){box-sizing:border-box;min-width:0}
.modal-content :is(input,select,textarea,button):focus-visible,
#tickerOverlayModal :is(button,input,select,textarea):focus-visible{
  outline:2px solid #7dd1ff;outline-offset:2px;
}
.modal-content .modal-actions{display:flex;align-items:center;justify-content:flex-end;flex-wrap:wrap;gap:8px}
.modal-content :is(.edit-section,.quality-board,.mpts-row,.output-row){box-sizing:border-box}
.modal-content .field-help{color:#92a7bd}
.modal-content :is(.edit-section-head,.transcode-section-caption,.quality-card>strong){color:#bfe5ff}
.modal-content :is(.form-row,.edit-field,.sat-field)>:is(input,select,textarea){max-width:100%}
.system-menu-root-actions{display:grid;gap:5px;border-top:1px solid rgba(125,209,255,.18);margin-top:7px;padding:9px 4px 4px}
.system-menu .system-menu-root-actions>.system-menu-item{display:flex;align-items:center;min-height:34px;padding:8px 10px;text-align:left;border-radius:8px}
.system-menu .system-menu-root-actions>.restart-button{background:rgba(255,184,77,.1);color:#ffdf9d}
.system-menu .system-menu-root-actions>.logout-button{background:rgba(255,95,95,.1);color:#ffc4c4}
.system-menu .system-menu-root-actions>.system-menu-item:hover{filter:brightness(1.2)}
.system-menu .system-menu-root-actions>.system-menu-item:focus-visible{outline:2px solid #7dd1ff;outline-offset:2px}
/* Release actions: visibly active during network checks and installation. */
.update-action-busy::before{content:'';width:12px;height:12px;flex:none;border:2px solid currentColor;border-right-color:transparent;border-radius:50%;animation:updateActionSpin .75s linear infinite;margin-right:8px}
@keyframes updateActionSpin{to{transform:rotate(360deg)}}
#binaryUpdateProgress{position:fixed;right:14px;bottom:14px;z-index:100005;width:min(380px,calc(100vw - 28px));box-sizing:border-box;background:#162638;border:1px solid rgba(125,209,255,.38);border-radius:11px;padding:12px 14px;box-shadow:0 12px 40px rgba(0,0,0,.55);color:#e4f4ff}
#binaryUpdateProgress[hidden]{display:none}
#binaryUpdateProgress{padding-right:40px}
#binaryUpdateClose{position:absolute;top:8px;right:8px;width:18px;height:18px;display:inline-flex;align-items:center;justify-content:center;padding:0;border:0;border-radius:50%;background:#d9363e;color:#fff;cursor:pointer;font-family:Arial,Helvetica,sans-serif;font-size:15px;font-weight:700;line-height:1;box-shadow:0 3px 8px rgba(0,0,0,.24)}
#binaryUpdateClose::before{content:'×';display:block;font-size:15px;font-weight:700;line-height:18px;color:#fff}
#binaryUpdateClose:hover{background:#f0444d;transform:scale(1.08)}
#binaryUpdateClose:focus-visible{outline:2px solid #74c9ff;outline-offset:2px}
html[data-dashboard-theme="light"] #binaryUpdateClose{background:#d9363e;color:#fff;border:0}

#binaryUpdateProgress .update-progress-label{font-size:.84rem;line-height:1.5}
#binaryUpdateProgress .update-progress-track{margin-top:9px;height:4px;border-radius:8px;background:rgba(255,255,255,.14);overflow:hidden}
#binaryUpdateProgress .update-progress-fill{height:100%;width:34%;background:#64caff;border-radius:8px;animation:updateProgressIndeterminate 1.2s ease-in-out infinite alternate}
#binaryUpdateProgress[data-phase=done] .update-progress-fill{width:100%;background:#4cdd95;animation:none}
#binaryUpdateProgress[data-phase=current] .update-progress-fill,#binaryUpdateProgress[data-phase=available] .update-progress-fill{width:100%;background:#64caff;animation:none}
#binaryUpdateProgress[data-phase=error] .update-progress-fill{width:100%;background:#ff7373;animation:none}
@keyframes updateProgressIndeterminate{from{transform:translateX(-105%)}to{transform:translateX(300%)}}


/* V327: ticker inputs use the same label, column and toolbar standards. */
#tickerOverlayModal{--settings-accent:#80cbff;--settings-gap:9px}
#tickerOverlayModal>section{box-sizing:border-box;min-width:0}
#tickerOverlayModal .ticker-main-grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:9px;align-items:end}
#tickerOverlayModal .ticker-current-template{min-height:51px;box-sizing:border-box;justify-content:center}
#tickerOverlayModal .ticker-settings-grid{display:grid;grid-template-columns:repeat(12,minmax(0,1fr));gap:9px;align-items:start}
#tickerOverlayModal .ticker-settings-grid>.ticker-setting{grid-column:span 2}
#tickerOverlayModal .ticker-settings-grid>.ticker-speed-setting{grid-column:span 4}
#tickerOverlayModal .ticker-setting{display:flex;flex-direction:column;gap:5px;min-width:0;color:var(--settings-accent)!important;font-size:11px;font-weight:700;line-height:1.3}
#tickerOverlayModal .ticker-setting> :is(input:not([type="checkbox"]),select,textarea){width:100%;max-width:100%;box-sizing:border-box}
#tickerOverlayModal .ticker-setting small{color:#91a9c2;font-size:10px;font-weight:400}
#tickerOverlayModal .ticker-enable-row{display:flex;align-items:center;gap:9px;flex-wrap:wrap;padding:8px 10px;border:1px solid rgba(125,209,255,.19);border-radius:9px;margin:9px 0;background:rgba(31,139,255,.045);color:var(--settings-accent)}
#tickerOverlayModal .ticker-enable-row small{color:#91a9c2;font-weight:400}
#tickerOverlayModal .ticker-text-section{margin:10px 0;min-width:0}
#tickerOverlayModal .ticker-text-section>label{display:block;color:var(--settings-accent);font-size:11px;font-weight:700}
#tickerOverlayModal .ticker-text-section textarea{display:block;width:100%;resize:vertical}
#tickerOverlayModal .ticker-upload-row,#tickerOverlayModal .ticker-position-row{display:flex;align-items:center;gap:8px;flex-wrap:wrap;margin:8px 0}
#tickerOverlayModal .ticker-position-row{padding:9px 10px;background:rgba(255,255,255,.025);border:1px solid rgba(125,209,255,.14);border-radius:9px}
#tickerOverlayModal .ticker-position-row strong{color:var(--settings-accent)}
#tickerOverlayModal .ticker-position-row button{min-width:36px;min-height:32px}
#tickerOverlayModal .ticker-position-row #tickerOffsetLabel{color:#b7cfe7;font-size:11px}
#tickerOverlayModal #tickerWindows{display:grid;gap:7px}
#tickerOverlayModal .tickerInterval{box-sizing:border-box;min-width:0}
#tickerOverlayModal .ticker-interval-fields{display:grid;grid-template-columns:minmax(88px,.6fr) repeat(2,minmax(120px,1fr)) auto;gap:9px;align-items:end}
#tickerOverlayModal .ticker-interval-enabled{display:flex;align-items:center;gap:6px;min-height:34px;color:var(--settings-accent);font-weight:700}
#tickerOverlayModal .ticker-interval-days{display:flex;gap:8px;flex-wrap:wrap;margin-top:8px}
#tickerOverlayModal .ticker-day-label{display:inline-flex;align-items:center;gap:4px;padding:4px 6px;border:1px solid rgba(125,209,255,.12);border-radius:7px;color:#a9cce7;font-size:11px;cursor:pointer}
#tickerOverlayModal .ticker-day-label:has(input:checked){background:rgba(31,139,255,.13);color:#e3f4ff}
#tickerOverlayModal button{cursor:pointer!important;transition:background .13s ease,border-color .13s ease,transform .08s ease}
#tickerOverlayModal button:active:not(:disabled){transform:translateY(1px);background:rgba(31,139,255,.26)!important}
#tickerOverlayModal button:disabled{opacity:.45;cursor:not-allowed!important}
#tickerOverlayModal .ticker-action-row{display:flex;justify-content:flex-end;align-items:center;gap:8px;flex-wrap:wrap;margin-top:9px}
#tickerOverlayModal .ticker-action-row button{min-height:34px}
#tickerOverlayModal .ticker-channel-option:hover{background:rgba(31,139,255,.09)}
#tickerOverlayModal .ticker-channel-check:focus-within{outline:1px solid #7dd1ff;outline-offset:2px;border-radius:4px}
#tickerOverlayModal .ticker-channel-edit:hover{border-color:#80cbff!important}
#tickerOverlayModal .ticker-settings-grid :is(input[type="color"]){height:34px;padding:3px!important;cursor:pointer}
#tickerOverlayModal #tickerPreview.ticker-preview-disabled{opacity:.55}
#tickerOverlayModal .ticker-add-interval{min-height:33px;margin:8px 0}
@media(max-width:720px){
  #tickerOverlayModal .ticker-settings-grid{grid-template-columns:repeat(2,minmax(0,1fr))}
  #tickerOverlayModal .ticker-settings-grid>.ticker-setting{grid-column:span 1}
  #tickerOverlayModal .ticker-settings-grid>.ticker-speed-setting{grid-column:1/-1}
  #tickerOverlayModal .ticker-interval-fields{grid-template-columns:repeat(2,minmax(0,1fr))}
  #tickerOverlayModal .ticker-interval-fields>.ticker-interval-enabled{grid-column:1/-1}
}
@media(max-width:480px){
  #tickerOverlayModal .ticker-main-grid,#tickerOverlayModal .ticker-settings-grid{grid-template-columns:1fr}
  #tickerOverlayModal .ticker-settings-grid>.ticker-speed-setting{grid-column:1}
  #tickerOverlayModal .ticker-interval-fields{grid-template-columns:1fr}
  #tickerOverlayModal .ticker-interval-fields>.ticker-interval-enabled{grid-column:1}
  #tickerOverlayModal .ticker-action-row>button{flex:1;min-width:0}
  .modal-content .modal-actions button{flex:1;min-width:0}
}


/* V10.8.444: opt-in light palette. All changes are presentation-only. */
html[data-dashboard-theme="light"]{color-scheme:light}
html[data-dashboard-theme="light"] body{background:#f1f5fa;color:#24344b}
html[data-dashboard-theme="light"] body:before{background:radial-gradient(circle at top left,rgba(72,152,225,.11),transparent 32%),linear-gradient(180deg,#f4f8fd,#e9f0f8)}
html[data-dashboard-theme="light"] header{background:rgba(255,255,255,.97);border-bottom-color:#cedae7;box-shadow:0 4px 18px rgba(34,68,105,.1);color:#24344b}
html[data-dashboard-theme="light"] :is(.header-left,.header-right,.header-monitor,.header-title-block,.server-name,.header-uptime){color:#324863}
html[data-dashboard-theme="light"] :is(.system-menu-list,.system-submenu-list){background:#fff;border-color:#d5e0eb;box-shadow:0 15px 30px rgba(38,77,124,.14)}
html[data-dashboard-theme="light"] :is(.system-menu-item,.system-menu summary,.system-submenu summary,.button-secondary){color:#263c55;background:#f7fafd;border-color:#d1dfeb}
html[data-dashboard-theme="light"] :is(.system-menu-item,.system-menu summary,.system-submenu summary,.button-secondary):hover{background:#e7f0fb}
html[data-dashboard-theme="light"] :is(.dvb-card-group,.non-dvb-tile-group,.input-subgroup){background:#f8fbff;border-color:#ccdaea;box-shadow:0 6px 22px rgba(37,74,111,.06)}
html[data-dashboard-theme="light"] :is(.dvb-card-group>summary,.input-subgroup>summary,.dvb-card-title,.input-subgroup-title,.non-dvb-tile-heading){color:#253c55}
html[data-dashboard-theme="light"] :is(.dvb-card-tiles,.input-subgroup-tiles,.system-submenu-list){border-top-color:#d7e3ef}
html[data-dashboard-theme="light"] .tile{background:#fff;border-color:#cddae8;box-shadow:0 8px 24px rgba(40,77,116,.1);color:#24344b}
html[data-dashboard-theme="light"] .tile:hover{border-color:#79aee6;box-shadow:0 11px 27px rgba(40,77,116,.16)}
html[data-dashboard-theme="light"] .tile.active{border-color:#26aa68}
html[data-dashboard-theme="light"] .tile.error{border-color:#db6262}
html[data-dashboard-theme="light"] .tile :is(.info,.info-row,.tile-uptime){color:#526980}
html[data-dashboard-theme="light"] .tile .info-row strong{color:#1f354d}
html[data-dashboard-theme="light"] .tile .title{color:#1d344e}
html[data-dashboard-theme="light"] .tile .badge{color:#146aaa;background:#e8f3ff}
html[data-dashboard-theme="light"] .tile .runtime-status{color:#4e647c}
html[data-dashboard-theme="light"] .tile .status-pill{color:#35516d;background:#e8f0f8}
html[data-dashboard-theme="light"] .tile .status-pill.active{color:#146d3e;background:#dbf5e5}
html[data-dashboard-theme="light"] .tile .status-pill.stopped{color:#a83d3d;background:#ffe5e5}
html[data-dashboard-theme="light"] .tile .decode-pill.clear{color:#146d3e;background:#d9f4e5}
html[data-dashboard-theme="light"] .tile .decode-pill.pes{color:#16734a;background:#edfff3;box-shadow:inset 0 0 0 1px #b6eccd}
html[data-dashboard-theme="light"] .tile .decode-pill.scrambled{color:#a83d3d;background:#ffe5e5}
html[data-dashboard-theme="light"] .tile .decode-pill.waiting{color:#805b17;background:#fff2d9}
html[data-dashboard-theme="light"] .tile .decode-pill.offline{color:#50667e;background:#e7edf5}
html[data-dashboard-theme="light"] .tile .dvb-meter{background:#dfe9f4;box-shadow:inset 0 0 0 1px #c9d7e6}

html[data-dashboard-theme="light"] .tile .controls button{background:#eaf1f8;color:#2a415a;border:1px solid #d4e0ec}
html[data-dashboard-theme="light"] .tile .controls button:hover{background:#dcebf9}
html[data-dashboard-theme="light"] :is(.modal,.modal.quality-open,.modal.stream-open){background:rgba(34,56,82,.4)}
html[data-dashboard-theme="light"] .modal-content{background:#fff;border-color:#d2dfeb;box-shadow:0 25px 60px rgba(37,66,100,.22);color:#24344b}
html[data-dashboard-theme="light"] .modal-content :is(.edit-section,.quality-card,.quality-board,.mpts-row,.output-row,.form-row,.settings-section){background-color:#f8fbff;border-color:#d6e2ee}
html[data-dashboard-theme="light"] .modal-content :is(.edit-section-head,.transcode-section-caption,.quality-card>strong){color:#225b8d}
html[data-dashboard-theme="light"] .modal-content :is(label,small,.field-help){color:#52657d}
html[data-dashboard-theme="light"] :is(input:not([type=checkbox]):not([type=radio]),select,textarea){background:#fff;color:#21374f;border-color:#b9cadc}
html[data-dashboard-theme="light"] :is(input,select,textarea)::placeholder{color:#788a9e}
html[data-dashboard-theme="light"] :is(.button-secondary,.system-menu-item,.tile .controls button):focus-visible{outline:2px solid #2686d6;outline-offset:2px}
html[data-dashboard-theme="light"] :is(.button-primary.save-clean,.button-secondary){background:#e8f1fa;color:#244361}
html[data-dashboard-theme="light"] :is(.modal-content .modal-actions,.stream-modal .modal-actions){background:#f7faff;border-top-color:#d6e1ed}
html[data-dashboard-theme="light"] #binaryUpdateProgress{background:#fff;color:#24405d;border-color:#9dc4e9;box-shadow:0 14px 30px rgba(44,78,112,.18)}
html[data-dashboard-theme="light"] :is(.dvb-card-fe,.dvb-card-meter){background:#eff5fc;border-color:#c5d8ea}
html[data-dashboard-theme="light"] :is(.dvb-card-fe-name,.dvb-card-status,.input-subgroup-count){color:#426787}
html[data-dashboard-theme="light"] .system-menu .system-menu-root-actions>.restart-button{color:#8a5b16;background:#fff2d7}
html[data-dashboard-theme="light"] .system-menu .system-menu-root-actions>.logout-button{color:#a52e36;background:#ffeff0}
@media(prefers-reduced-motion:reduce){html[data-dashboard-theme="light"] .tile{transition:none}}

/* V10.8.450: light-theme contrast pass for inherited dark-theme labels.
   Only apply to the light palette; leave colored badges and filled actions intact. */
html[data-dashboard-theme="light"] :is(.header-left .title,.header-monitor strong,.header-monitor .status span){color:#203a58}
html[data-dashboard-theme="light"] .system-menu .system-submenu[open]>summary{color:#1e568a;background:#e5f1ff}
html[data-dashboard-theme="light"] :is(.modal-content h1,.modal-content h2,.modal-content h3,.connection-monitor-head h3,.quality-decode strong,.quality-card strong,.about-row span,.about-row a,.unknown-connection-stream,.sat-meter-head strong,.cam-row .cam-name,.mpts-name){color:#223a54}
html[data-dashboard-theme="light"] :is(.sat-meter-head,.cam-device,.mpts-endpoint,.mpts-services,.connection-monitor-head,.about-row,.modal-content p,.modal-content li){color:#445d79}
html[data-dashboard-theme="light"] :is(.modal-content .form-row,.modal-content .sat-field,.modal-content .cam-head,.modal-content .cam-row,.modal-content .mpts-row,.modal-content .subscriber-row,.modal-content .quality-card,.modal-content .edit-section){color:#28435e}
html[data-dashboard-theme="light"] :is(.cam-head strong,.mpts-row strong,.subscriber-row strong,.sat-meter strong,.stream-modal strong,.quality-board strong){color:#213e5c}
html[data-dashboard-theme="light"] :is(.modal-content input:not([type=checkbox]):not([type=radio]),.modal-content select,.modal-content textarea,.sat-field input,.sat-field select,.subscriber-row input){background:#fff;color:#1f3650;border-color:#b9c9da}
html[data-dashboard-theme="light"] :is(.modal-content input,.modal-content select,.modal-content textarea):disabled{background:#e8eef5;color:#63778b}
html[data-dashboard-theme="light"] .tile .controls .stop-button{color:#a32b36;background:#ffebed;border-color:#efc2c5}
html[data-dashboard-theme="light"] .tile .controls .copy-button.copied{color:#155d37;background:#daf3e5}
html[data-dashboard-theme="light"] .tile .controls .copy-button.copy-error{color:#81580d;background:#fff1d2}
html[data-dashboard-theme="light"] :is(.button-danger,.output-row .remove-output,.subscriber-row .remove-subscriber,.block-client,.blocked-ip-row){color:#a6313f;background:#ffebed;border-color:#efbec4}
html[data-dashboard-theme="light"] .reset-session{color:#82530b;background:#fff1d8;border-color:#ead29c}
html[data-dashboard-theme="light"] :is(.modal-content .field-help,.modal-content small,.sat-field label,.modal-content .form-row label){color:#516b85}
html[data-dashboard-theme="light"] .tvp-dialog{background:#fff;color:#243a53;border-color:#ceddeb;box-shadow:0 22px 55px rgba(29,60,94,.24)}
html[data-dashboard-theme="light"] .tvp-close{background:#e7eff9;color:#29435f}
html[data-dashboard-theme="light"] .tvp-status{color:#536b83}
html[data-dashboard-theme="light"] .tvp-error{color:#b43835}
html[data-dashboard-theme="light"] #tickerOverlayModal h2{color:#23415f!important}
html[data-dashboard-theme="light"] :is(.edit-section-head,.quality-card>strong,.modal-content .transcode-section-caption){color:#255d90}
html[data-dashboard-theme="light"] .epg-hover-tooltip .epg-hover-heading{color:inherit}

/* V10.8.450: restore distinct controls and visible running tiles in LIGHT mode only. */
html[data-dashboard-theme="light"] .tile.active{
  background:linear-gradient(180deg,#f2fff7 0%,#ffffff 44%);
  border:2px solid #20a567;
  box-shadow:0 0 0 2px rgba(24,166,95,.17),0 9px 24px rgba(29,106,70,.15);
}
html[data-dashboard-theme="light"] .tile.active:before{
  background:linear-gradient(180deg,#26c87b,#138a50);width:5px;
}
html[data-dashboard-theme="light"] .tile.active:hover{
  border-color:#138f52;
  box-shadow:0 0 0 2px rgba(24,166,95,.24),0 12px 28px rgba(29,106,70,.19);
}
html[data-dashboard-theme="light"] .tile.error{
  background:linear-gradient(180deg,#fff3f4 0%,#fff 48%);
  border:2px solid #d65361;
  box-shadow:0 0 0 1px rgba(214,83,97,.15),0 8px 20px rgba(100,38,48,.10);
}
html[data-dashboard-theme="light"] .tile.error:before{background:#d65361;width:5px}
html[data-dashboard-theme="light"] .tile .controls button{
  transition:background-color .16s ease,border-color .16s ease,box-shadow .16s ease,transform .1s ease;
}
html[data-dashboard-theme="light"] .tile .controls button.start-button{
  color:#12663a;background:#d8f5e4;border-color:#96d9b1;
  box-shadow:inset 0 0 0 1px rgba(24,156,81,.16);
}
html[data-dashboard-theme="light"] .tile .controls button.start-button:hover{
  background:#bcebcf;box-shadow:0 0 0 2px #83d2a5;
}
html[data-dashboard-theme="light"] .tile .controls button.stop-button{
  color:#a52f39;background:#ffe5e7;border-color:#eaa8af;
  box-shadow:inset 0 0 0 1px rgba(201,68,82,.16);
}
html[data-dashboard-theme="light"] .tile .controls button.stop-button:hover{
  background:#ffd0d5;box-shadow:0 0 0 2px #eaa4ad;
}
html[data-dashboard-theme="light"] .tile .controls button[data-stream-action="edit"]{
  color:#81520c;background:#fff0d0;border-color:#ecd39d;
  box-shadow:inset 0 0 0 1px rgba(175,123,31,.13);
}
html[data-dashboard-theme="light"] .tile .controls button[data-stream-action="edit"]:hover{
  background:#ffe1a7;box-shadow:0 0 0 2px #e9ca8d;
}
html[data-dashboard-theme="light"] .tile .controls button.quality-button{
  color:#105e85;background:#def3ff;border-color:#9bcee6;
  box-shadow:inset 0 0 0 1px rgba(24,132,192,.13);
}
html[data-dashboard-theme="light"] .tile .controls button.quality-button:hover{
  background:#bae6fb;box-shadow:0 0 0 2px #83c6e4;
}
html[data-dashboard-theme="light"] .tile .controls button.copy-button{
  color:#66429b;background:#eee5ff;border-color:#c9b5ed;
  box-shadow:inset 0 0 0 1px rgba(116,74,188,.13);
}
html[data-dashboard-theme="light"] .tile .controls button.copy-button:hover{
  background:#dfceff;box-shadow:0 0 0 2px #bea5ec;
}
html[data-dashboard-theme="light"] .tile .controls button.copy-button.copied{
  color:#155d37;background:#d3f2de;border-color:#8bd2a7;
}
html[data-dashboard-theme="light"] .tile .controls button.copy-button.copy-error{
  color:#81580d;background:#fff1d2;border-color:#e8c879;
}
html[data-dashboard-theme="light"] .tile .controls button:focus-visible{
  outline:2px solid #257ecc;outline-offset:2px;
}
html[data-dashboard-theme="light"] .tile .controls button:disabled{
  opacity:.48;cursor:wait;box-shadow:none;
}
/* Keep hover/keyboard feedback in dialogs and menus, but preserve semantic button fills. */
html[data-dashboard-theme="light"] :is(.modal-content button,.system-menu-item,.system-submenu>summary,.period-tabs button,.button-secondary):not(:disabled):hover{
  box-shadow:0 0 0 1px rgba(38,134,210,.38),0 3px 12px rgba(42,115,182,.13);
  filter:brightness(.97);
}
html[data-dashboard-theme="light"] :is(.modal-content button,.system-menu-item,.system-submenu>summary,.period-tabs button,.button-secondary):focus-visible{
  outline:2px solid #2686d6;outline-offset:2px;
}
html[data-dashboard-theme="light"] :is(.modal-content button,.system-menu-item,.period-tabs button):not(:disabled):active{
  box-shadow:inset 0 0 0 2px rgba(38,134,210,.4);
}

/* V10.8.455: readable light theme in all dashboard dialogs; no effect on dark theme. */
html[data-dashboard-theme="light"] .modal-content,
html[data-dashboard-theme="light"] .modal-content :is(div,span,p,li,td,th,dt,dd,summary,fieldset,legend){
  color:#25364b;
}
html[data-dashboard-theme="light"] .modal-content :is(h1,h2,h3,h4,h5,h6,strong,b,label,.form-label,.field-label,.option-title){
  color:#152b43;
}
html[data-dashboard-theme="light"] .modal-content :is(small,.hint,.field-help,.description,.muted,.secondary,.help-text){
  color:#42566d;
}
html[data-dashboard-theme="light"] .modal-content :is(input,select,textarea,pre,code){
  color:#152b43;background-color:#fff;border-color:#b9cbdc;
}
html[data-dashboard-theme="light"] .modal-content :is(input,textarea)::placeholder{color:#536b82;opacity:1}
html[data-dashboard-theme="light"] .modal-content :is(.quality-board,.quality-charts,.quality-output-chart,.quality-card,.quality-details,.quality-table){
  background:#fff;color:#22354a;border-color:#ccd9e6;
}
html[data-dashboard-theme="light"] :is(.quality-board,.quality-board canvas){background:#fff}
html[data-dashboard-theme="light"] .quality-output-chart-head,
html[data-dashboard-theme="light"] .quality-output-chart-head :is(strong,span){color:#253b54}
/* Intentional semantic actions remain colored on light backgrounds. */
html[data-dashboard-theme="light"] .modal-content :is(.button-primary,.button-danger,.modal-close,.status-pill,.badge){
  color:inherit;
}

/* V10.8.456: high-contrast light mode for all API/config dialogs and network monitor. */
html[data-dashboard-theme="light"] :is(.modal-content.quality-modal,.modal-content.stream-modal,.modal-content.network-modal,.modal-content){
  background:#fff;color:#172b43;border-color:#c2d3e5;
}
html[data-dashboard-theme="light"] :is(.modal-content h2,.modal-content h3,.modal-content h4,.modal-content .form-row label,.modal-content .form-row strong,.modal-content .cam-name,.modal-content .cam-head strong){
  color:#152b43;
}
html[data-dashboard-theme="light"] :is(.modal-content .cam-empty,.modal-content .cam-row,.modal-content .cam-device,.modal-content .field-help,.modal-content .form-hint,.modal-content .hint,.modal-content .network-empty){
  color:#354e6b;
}
html[data-dashboard-theme="light"] .network-table{color:#172b43;background:#fff}
html[data-dashboard-theme="light"] .network-table :is(td,th){color:#172b43;border-bottom-color:#d7e1eb}
html[data-dashboard-theme="light"] .network-table th{color:#294966;font-weight:700}
html[data-dashboard-theme="light"] :is(.network-empty,.connection-monitor-hint){color:#3d5670}
html[data-dashboard-theme="light"] .modal-content :is(.form-grid,.form-row,.cam-row,.network-table,.network-table td,.cam-empty){background-color:transparent}
html[data-dashboard-theme="light"] .modal-content :is(.button-secondary,.period-tabs button:not(.active)){
  background:#e7eff9;color:#173851;border-color:#bfd2e5;
}
html[data-dashboard-theme="light"] .modal-content .button-primary{color:#fff}
html[data-dashboard-theme="light"] .modal-content .modal-close{color:#fff}
html[data-dashboard-theme="light"] .quality-head :is(.quality-title,.quality-title small,.quality-refresh,.quality-output-select,.quality-legend,.quality-legend .value,.quality-legend .unit){color:#2c455f}
html[data-dashboard-theme="light"] :is(.quality-stats,.quality-details,.quality-output-chart-head,.quality-output-chart-head strong,.quality-output-chart-head span){color:#223a55}

/* Responsive multilingual controls and dialogs (RU/EN/HR/DE). */
.language-picker{display:inline-flex;align-items:center;gap:0;min-width:0;flex:0 0 auto;font-size:.75rem;white-space:nowrap}
.language-picker .language-picker-label{position:absolute;width:1px;height:1px;margin:-1px;padding:0;overflow:hidden;clip:rect(0,0,0,0);white-space:nowrap;border:0}
.language-picker select{width:68px;min-width:68px;max-width:68px;min-height:30px;border-radius:8px;padding:4px 6px;border:1px solid rgba(125,209,255,.3);background:#1b2635;color:#f2f6ff;font:inherit;cursor:pointer}
.language-picker select:focus-visible{outline:2px solid #59b7ff;outline-offset:2px}
html[data-dashboard-theme="light"] .language-picker select{background:#fff;color:#23415e;border-color:#b8ccdf}
.header-right{min-width:0;max-width:100%;justify-content:flex-end}
.header-left,.header-right,.header-monitor,.system-menu{min-width:0}
.system-menu-list{max-width:min(92vw,350px);min-width:min(240px,92vw);overflow-wrap:anywhere}
.modal-content,.modal-content :is(.form-grid,.form-row,.edit-section,.input-main-row,.row-inline,.modal-actions){min-width:0;max-width:100%;box-sizing:border-box}
.modal-content :is(h1,h2,h3,h4,label,summary,.field-help,.form-hint,button){overflow-wrap:break-word}
.modal-content :is(input,select,textarea){min-width:0;max-width:100%;box-sizing:border-box}
.modal-content :is(table,.network-table){max-width:100%}
.modal-content :is(.table-wrap,.table-scroll,.network-table-wrap){max-width:100%;overflow-x:auto}
.stream-modal .input-main-row{grid-template-columns:repeat(auto-fit,minmax(min(100%,190px),1fr))}
@media(max-width:900px){.header-right{flex-wrap:wrap}.stream-modal .form-grid>.form-row:not(.full){grid-column:span 12}}
@media(max-width:560px){.language-picker{flex:0 0 auto}.language-picker select{width:68px;min-width:68px;max-width:68px}.modal{padding:8px}.modal-content{padding:14px;border-radius:14px}.stream-modal .input-main-row{grid-template-columns:minmax(0,1fr)}}

/* WISI external EPG: keep source picker and name-search usable with
   large provider catalogs, without building thousands of DOM options. */
.wisi-xmltv-row{display:flex;flex-wrap:wrap;align-items:flex-start;gap:8px;
  min-width:0;padding:10px;border:1px solid rgba(125,209,255,.17);border-radius:10px}
.wisi-xmltv-fields{flex:2 1 340px;min-width:min(100%,260px);
  display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:8px}
.wisi-xmltv-fields label{display:grid;gap:4px;min-width:0;font-size:.75rem}
.wisi-xmltv-fields :is(input,select){width:100%;min-width:0;max-width:100%;
  box-sizing:border-box}
.wisi-xmltv-fields .wisi-xmltv-matches-label{grid-column:1/-1}
.wisi-xmltv-fields [data-wisi-xmltv-matches]{min-height:95px;max-height:140px}
.wisi-xmltv-ids{display:flex;flex:1 1 285px;min-width:0;flex-wrap:wrap;
  align-items:center;gap:5px;font-size:.75rem}
.wisi-xmltv-ids input[type="number"]{max-width:75px;min-width:60px;box-sizing:border-box}
@media(max-width:560px){.wisi-xmltv-fields{grid-template-columns:minmax(0,1fr)}}

/* Virtual WISI EPG tiles are configuration-only, never media streams. */
.wisi-config-output{border:1px solid rgba(72,96,121,.65);border-radius:9px;padding:10px;margin:8px 0}
.wisi-config-output>summary{cursor:pointer;padding:5px;overflow-wrap:anywhere}
.wisi-config-output .field-help{display:block;margin:8px 0}
/* V584: WISI EPG spoiler behaves like DVB transponder accordion. */
.wisi-epg-group{margin-top:10px;overflow:hidden;grid-column:1/-1}
.wisi-epg-group>summary{list-style:none;display:grid;
  grid-template-columns:minmax(0,1fr) 56px minmax(0,1fr);
  align-items:center;gap:8px;min-height:52px;padding:5px 10px;
  cursor:pointer;user-select:none;color:#d8e9f9}
.wisi-epg-group>summary::-webkit-details-marker{display:none}
.wisi-epg-group>summary::marker{content:""}
.wisi-epg-group>summary:hover{background:rgba(57,145,227,.08)}
.wisi-epg-group>summary:focus-visible{outline:2px solid #5ebcff;outline-offset:-2px}
.wisi-epg-title{min-width:0;overflow:hidden;text-overflow:ellipsis;
  white-space:nowrap;font-size:.78rem}
.wisi-epg-spoiler-space{grid-column:2;justify-self:center;display:flex;
  align-items:center;justify-content:center;width:52px;min-height:40px;
  color:#7dd1ff;pointer-events:none;user-select:none}
.wisi-epg-spoiler-space:after{content:"▼";font-size:26px;line-height:1}
.wisi-epg-group[open] .wisi-epg-spoiler-space:after{content:"▲"}
.wisi-epg-count{grid-column:3;justify-self:end;color:#9fe7b3;
  font-size:.72rem;font-variant-numeric:tabular-nums}
.wisi-epg-tiles{padding:10px 12px;border-top:1px solid rgba(255,255,255,.07)}
/* Unlike 252px media cards, WISI EPG cards use their own compact geometry. */
.wisi-epg-tile{min-width:0;height:184px;min-height:184px;
  padding:7px 10px 8px 14px;gap:3px}
.wisi-epg-tile .title{overflow-wrap:anywhere}
.wisi-epg-tile .info{min-width:0;gap:2px}
.wisi-epg-tile .info-row{line-height:13px}
.wisi-epg-tile .info-row span{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.wisi-epg-tile .controls{margin-top:auto;flex:0 0 auto;display:grid;
  grid-template-columns:repeat(2,minmax(0,1fr));gap:5px;align-items:center}
.wisi-epg-tile .controls button{min-width:0;min-height:25px}
.wisi-epg-tile .controls .wisi-epg-auto-start{grid-column:1/-1;display:inline-flex;
  align-items:center;gap:6px;min-width:0;font-size:.7rem;
  white-space:nowrap;cursor:pointer;user-select:none}
.wisi-epg-tile .controls .wisi-epg-auto-start input{margin:0;accent-color:#31b77a;flex:none}
.wisi-epg-tile .controls .wisi-epg-auto-start input:focus-visible{outline:2px solid #59b7ff;outline-offset:2px}
@media(max-width:560px){
  .wisi-epg-group>summary{grid-template-columns:minmax(0,1fr) 42px minmax(0,1fr);gap:4px;padding:6px}
  .wisi-epg-spoiler-space{width:40px}
  .wisi-epg-tiles{padding:8px}
}
html[data-dashboard-theme="light"] .wisi-epg-group>summary{color:#253c55}
html[data-dashboard-theme="light"] .wisi-epg-group>summary:hover{background:#e9f4ff}
html[data-dashboard-theme="light"] .wisi-epg-tiles{border-top-color:#d7e3ef}
.wisi-epg-channel-list{display:grid;gap:8px;max-height:54vh;overflow:auto;margin:10px 0}
.wisi-epg-channel-row{display:flex;align-items:center;gap:12px;justify-content:space-between;
  padding:10px;border:1px solid rgba(125,209,255,.2);border-radius:9px;min-width:0;flex-wrap:wrap}
.wisi-epg-channel-main{display:grid;gap:4px;flex:1 1 230px;min-width:0;overflow-wrap:anywhere}
.wisi-epg-channel-main small{font-size:.7rem;color:var(--muted,#9aabba)}
.wisi-epg-channel-buttons{display:flex;gap:6px;flex-wrap:wrap}
.wisi-epg-edit-fields{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:10px;min-width:0}
.wisi-epg-edit-fields label{display:grid;gap:4px;min-width:0}
.wisi-epg-edit-fields label input,.wisi-epg-edit-fields label select{width:100%;max-width:100%;min-width:0}
.wisi-epg-ids{display:flex;gap:10px;flex-wrap:wrap;margin-top:10px}
.wisi-epg-ids label{display:grid;gap:4px;font-size:.75rem;flex:1 1 90px}
.wisi-epg-ids input{max-width:100%;box-sizing:border-box}
@media(max-width:560px){.wisi-epg-edit-fields{grid-template-columns:minmax(0,1fr)}}

/* V601: optional Astra/Cesbo-style compact channel tile mode. The existing
   dashboard remains the default and its style is unchanged unless selected. */
#tiles.tiles-cesbo .tile-grid:not(.wisi-epg-tiles){
  grid-template-columns:repeat(auto-fill,minmax(min(100%,145px),1fr));
  gap:5px;
}
/* DVB-T/T2 MUX spoilers now use the same top-level layout as DVB-S/S2.
   Keep this independent of the optional compact tile-grid rules. */
#tiles.tiles-cesbo .tile[data-stream-id]{
  height:60px;min-height:60px;padding:6px 28px 6px 7px;
  gap:2px;border-radius:3px;background:#f9fafb;color:#243344;
  box-shadow:none;transform:none;overflow:hidden;border:1px solid #cbd5df;
  transition:background-color .15s,border-color .15s;
}
#tiles.tiles-cesbo .tile[data-stream-id]:before{display:none}
#tiles.tiles-cesbo .tile[data-stream-id].active{border-color:#80c493}
#tiles.tiles-cesbo .tile[data-stream-id].error{border-color:#e47b7b}
#tiles.tiles-cesbo .tile[data-stream-id].cesbo-no-output,
#tiles.tiles-cesbo .tile[data-stream-id].cesbo-no-output:hover{
  border-color:#e47b7b;
}
#tiles.tiles-cesbo .tile[data-stream-id]:hover{background:#f1f6fc;border-color:#5e9bd0;transform:none}
#tiles.tiles-cesbo .tile[data-stream-id] .top{
  padding-right:0;min-height:0;height:auto;overflow:visible;display:block;
}
#tiles.tiles-cesbo .tile[data-stream-id] .top>.tile-heading{min-width:0;width:100%}
#tiles.tiles-cesbo .tile[data-stream-id] .title{
  color:#263442;font-size:12px;font-weight:500;line-height:17px;
  overflow:hidden;text-overflow:ellipsis;white-space:nowrap;
}
#tiles.tiles-cesbo .tile[data-stream-id] .status-line,
#tiles.tiles-cesbo .tile[data-stream-id] .dvb-meters,
#tiles.tiles-cesbo .tile[data-stream-id] .info,
#tiles.tiles-cesbo .tile[data-stream-id] .controls,
#tiles.tiles-cesbo .tile[data-stream-id] .tile-actions .badge,
#tiles.tiles-cesbo .tile[data-stream-id] .tile-actions .delete-button{
  display:none!important;
}
#tiles .tile[data-stream-id] .cesbo-compact-status,
#tiles .tile[data-stream-id] .cesbo-menu-trigger{display:none}
#tiles.tiles-cesbo .tile[data-stream-id] .cesbo-compact-status{
  display:block;font:400 11px/15px Arial,Helvetica,sans-serif;
  color:#9aa1ab;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;
}
#tiles.tiles-cesbo .tile[data-stream-id] .cesbo-compact-status.online{color:#4eaa68}
#tiles.tiles-cesbo .tile[data-stream-id] .cesbo-compact-status.no-output{color:#d75c59}
#tiles.tiles-cesbo .tile[data-stream-id] .cesbo-compact-status.pending{color:#a16b20}
#tiles.tiles-cesbo .tile[data-stream-id] .tile-actions{right:3px;top:3px}
#tiles.tiles-cesbo .tile[data-stream-id] .cesbo-menu-trigger{
  display:inline-flex;align-items:center;justify-content:center;
  width:24px;height:24px;padding:0;border:0;border-radius:3px;
  background:transparent;color:#648eab;font-size:20px;font-weight:700;
  line-height:1;cursor:pointer;
}
#tiles.tiles-cesbo .tile[data-stream-id] .cesbo-menu-trigger:hover,
#tiles.tiles-cesbo .tile[data-stream-id] .cesbo-menu-trigger[aria-expanded="true"]{
  background:#e1ecf5;color:#185c92;
}
.cesbo-tile-menu-popup{
  position:fixed;z-index:19;box-sizing:border-box;
  display:grid;gap:2px;width:196px;max-width:calc(100vw - 16px);
  padding:5px;background:#fff;color:#22354b;border:1px solid #aec7dc;
  border-radius:5px;box-shadow:0 12px 32px rgba(0,0,0,.22);
}
.cesbo-tile-menu-popup[hidden]{display:none}
.cesbo-tile-menu-popup button{
  width:100%;border:0;border-radius:3px;text-align:left;cursor:pointer;
  color:inherit;background:transparent;padding:8px 10px;font-size:12px;
}
.cesbo-tile-menu-popup button:hover,
.cesbo-tile-menu-popup button:focus-visible{background:#e8f2fa;outline:0}
.cesbo-tile-menu-popup button[data-stream-action="delete"]{color:#b82e35}
.cesbo-tile-menu-popup button:disabled{opacity:.5;cursor:wait}
.tile-layout-picker{display:grid;gap:5px;margin:9px 0 14px}
.tile-layout-picker label{display:flex;align-items:center;gap:9px;padding:9px 10px;
  border:1px solid rgba(125,209,255,.22);border-radius:7px;cursor:pointer}
.tile-layout-picker label:has(input:checked){border-color:#53b2e9;background:rgba(83,178,233,.12)}
.tile-layout-picker input{accent-color:#36a2ed}
.tile-layout-picker small{font-size:10px;opacity:.74}
@media(max-width:460px){
  #tiles.tiles-cesbo .tile-grid:not(.wisi-epg-tiles){grid-template-columns:repeat(auto-fill,minmax(min(100%,125px),1fr))}
}

/* WISI EPG virtual tiles follow the same compact mode without sharing
   stream actions; their menu uses /api/epg-udp/action independently. */
#tiles.tiles-cesbo .wisi-epg-tiles{grid-template-columns:repeat(auto-fill,minmax(min(100%,145px),1fr));gap:5px}
#tiles.tiles-cesbo .wisi-epg-tile{
  height:60px;min-height:60px;padding:6px 28px 6px 7px;gap:2px;
  background:#f9fafb;color:#263442;border:1px solid #cbd5df;
  border-radius:3px;box-shadow:none;transform:none;overflow:hidden
}
#tiles.tiles-cesbo .wisi-epg-tile.active{border-color:#80c493}
#tiles.tiles-cesbo .wisi-epg-tile:before{display:none}
#tiles.tiles-cesbo .wisi-epg-tile .top{min-height:0;height:auto;padding-right:0}
#tiles.tiles-cesbo .wisi-epg-tile .title{font-size:12px;color:#263442;font-weight:500;line-height:17px}
#tiles.tiles-cesbo .wisi-epg-tile .status-line,
#tiles.tiles-cesbo .wisi-epg-tile .info,
#tiles.tiles-cesbo .wisi-epg-tile .controls,
#tiles.tiles-cesbo .wisi-epg-tile .tile-actions{display:none!important}
#tiles.tiles-cesbo .wisi-epg-tile .cesbo-compact-status{
  display:block;color:#9aa1ab;font:400 11px/15px Arial,Helvetica,sans-serif
}
#tiles.tiles-cesbo .wisi-epg-tile.active .cesbo-compact-status{color:#4eaa68}
#tiles.tiles-cesbo .wisi-epg-tile .wisi-menu-trigger{
  display:inline-flex;position:absolute;top:3px;right:3px;
  align-items:center;justify-content:center;width:24px;height:24px;
  border:0;border-radius:3px;padding:0;background:transparent;
  color:#648eab;font-size:20px;line-height:1;cursor:pointer;z-index:2
}
#tiles.tiles-cesbo .wisi-epg-tile .wisi-menu-trigger:hover{background:#e1ecf5;color:#185c92}
#tiles .wisi-epg-tile .cesbo-compact-status,
#tiles .wisi-epg-tile .wisi-menu-trigger{display:none}

/* V603: Compact Astra/Cesbo follows the dashboard theme. The compact
   light palette above stays intact; do not change the standard tile view. */
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id],
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .wisi-epg-tile{
  background:#172332;color:#e8f3ff;border-color:#34475d;
}
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id]:hover,
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .wisi-epg-tile:hover{
  background:#213249;border-color:#6a9bc6;
}
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id].active,
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .wisi-epg-tile.active{
  background:#162e2a;border-color:#39bd81;
}
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id].cesbo-no-output,
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id].cesbo-no-output:hover,
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id].error{
  background:#34232c;border-color:#ff737b;
}
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id] .title,
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .wisi-epg-tile .title{
  color:#f0f6ff;
}
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id] .cesbo-compact-status,
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .wisi-epg-tile .cesbo-compact-status{
  color:#b0c2d5;
}
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id] .cesbo-compact-status.online,
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .wisi-epg-tile.active .cesbo-compact-status{
  color:#78e0a1;
}
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id] .cesbo-compact-status.no-output{
  color:#ff999e;
}
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id] .cesbo-compact-status.pending{
  color:#f7c271;
}
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id] .cesbo-menu-trigger,
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .wisi-epg-tile .wisi-menu-trigger{
  color:#b8d9f4;
}
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id] .cesbo-menu-trigger:hover,
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .tile[data-stream-id] .cesbo-menu-trigger[aria-expanded="true"],
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .wisi-epg-tile .wisi-menu-trigger:hover,
html:not([data-dashboard-theme="light"]) #tiles.tiles-cesbo .wisi-epg-tile .wisi-menu-trigger[aria-expanded="true"]{
  background:#304861;color:#fff;
}
html:not([data-dashboard-theme="light"]) .cesbo-tile-menu-popup{
  background:#1b2a3a;color:#f1f7ff;border-color:#506d88;
  box-shadow:0 14px 36px rgba(0,0,0,.55);
}
html:not([data-dashboard-theme="light"]) .cesbo-tile-menu-popup button:hover,
html:not([data-dashboard-theme="light"]) .cesbo-tile-menu-popup button:focus-visible{
  background:#2a4660;
}
html:not([data-dashboard-theme="light"]) .cesbo-tile-menu-popup button[data-stream-action="delete"]{
  color:#ff989e;
}

.modal-content.graphics-modal{width:min(940px,100%);padding:12px 16px;font-size:12px}
.graphics-modal h2{font-size:16px;margin:0 0 10px}
.graphics-modal .graphics-top{display:flex;align-items:center;gap:8px;margin-bottom:8px;padding-right:24px}
.graphics-modal .graphics-top select{flex:1;min-width:0}
.graphics-modal .graphics-layout{display:grid;grid-template-columns:minmax(0,1.4fr) minmax(230px,1fr);gap:12px;align-items:start}
.graphics-modal .graphics-options{display:grid;gap:8px}
.graphics-modal :is(input,select,button,summary,label,small,p){font-size:11px!important}
.graphics-modal :is(input:not([type=checkbox]),select){padding:5px 7px;min-height:28px;width:100%;box-sizing:border-box}
.graphics-modal .graphics-region-fields{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:5px;margin:6px 0}
.graphics-modal .graphics-region-fields label{display:grid;gap:3px;min-width:0}
.graphics-modal .graphics-options details{padding:8px;min-width:0}
.graphics-modal .graphics-options summary{font-weight:700;cursor:pointer;margin-bottom:6px}
.graphics-modal .graphics-options label{display:block;margin:5px 0}
.graphics-modal .graphics-options .checkbox-inline{display:flex;gap:6px;align-items:center}
.graphics-modal .graphics-preview-tools{display:flex;gap:6px;flex-wrap:wrap;margin-bottom:6px}
.graphics-modal .graphics-preview-tools button{flex:1;min-width:100px;padding:5px}
.graphics-modal .graphics-preview-tools button[aria-pressed=true]{border-color:#7dd1ff;background:#173c58;color:#fff}
.graphics-modal #graphicsPreview{width:100%;height:auto;display:block;border:1px solid #40536b;background:#111923;touch-action:none;user-select:none;box-sizing:border-box}
.graphics-modal .graphics-note{display:block;font-size:11px;line-height:1.4;opacity:.85;margin:6px 0}
.graphics-modal .modal-actions{margin-top:10px}
.graphics-modal #graphicsStatus{overflow-wrap:anywhere;font-size:11px;min-height:15px}
@media(max-width:690px){.graphics-modal .graphics-layout{grid-template-columns:1fr}.graphics-modal .graphics-top{flex-wrap:wrap}}
</style>
</head>
<body>
<header>
<div class="header-left">
<div class="header-title-block">
<div class="title">Control Panel</div>
<div class="server-name" id="headerServerName">DVBStreamer5</div>
<div class="header-uptime"><span data-i18n="uptime">Uptime</span>: <span id="programUptime">—</span></div>
</div>
<div class="header-monitor">
<div class="header-monitor-group">
<span class="metric"><strong>CPU</strong> <span id="cpuLoad">—%</span></span>
<span class="metric"><strong>RAM</strong> <span id="ramLoad">—%</span></span>
<span class="metric"><strong>GPU</strong> <span id="gpuLoad">—</span></span>
</div>
<div class="header-monitor-group">
<span class="status"><strong data-i18n="total">Total:</strong> <span id="totalCount">0</span></span>
<span class="status"><strong data-i18n="active">Active:</strong> <span id="activeCount">0</span></span>
</div>
</div>
</div>
<div class="header-tile-search" role="search" aria-label="Поиск каналов">
<span class="header-tile-search-icon" aria-hidden="true">⌕</span>
<input type="search" id="tileSearchInput" autocomplete="off" spellcheck="false"
       placeholder="Например: Мир 24, 239.1.1.1"
       data-placeholder-ru="Например: Мир 24, 239.1.1.1"
       data-placeholder-en="e.g. Sport TV, 239.1.1.1"
       data-placeholder-hr="Npr. Sport TV, 239.1.1.1"
       data-placeholder-de="Z. B. Sport TV, 239.1.1.1"
       aria-label="Поиск канала, устройства, IP, домена или подсети"
       oninput="setTileSearch(this.value)"
       onkeydown="if(event.key==='Escape'){event.preventDefault();clearTileSearch()}">
<button type="button" id="tileSearchClear" class="header-tile-search-clear"
        aria-label="Очистить поиск" title="Очистить поиск" hidden
        onclick="clearTileSearch()">×</button>
</div>
<div class="header-right">
<label class="language-picker" for="languageSelect"><span class="language-picker-label" id="languagePickerLabel">Language</span><select id="languageSelect" aria-labelledby="languagePickerLabel" onchange="selectInterfaceLanguage(this.value)"><option value="en">EN</option><option value="ru">RU</option><option value="hr">HR</option><option value="de">DE</option></select></label>
<details class="system-menu" id="systemMenu">
<summary class="button-secondary" data-i18n="system">Menu</summary>
<div class="system-menu-list">
<details class="system-submenu">
<summary data-ui-ru="Вещание" data-ui-en="Broadcast" data-ui-hr="Emitiranje">Вещание</summary>
<div class="system-submenu-list">
<button class="system-menu-item" onclick="openPlaylistModal();closeSystemMenu()" data-i18n="playlist">VLC playlist</button>

<button class="system-menu-item" onclick="openMptsModal();closeSystemMenu()">MPTS</button>
<button class="system-menu-item" onclick="openXmltvModal();closeSystemMenu()" data-ui-ru="Источники XMLTV" data-ui-en="XMLTV sources" data-ui-hr="XMLTV izvori">Источники XMLTV</button>
<button class="system-menu-item" onclick="openWisiEpgUdpModal();closeSystemMenu()" data-ui-ru="EPG UDP для WISI" data-ui-en="WISI EPG UDP" data-ui-hr="EPG UDP za WISI">EPG UDP для WISI</button>
<button class="system-menu-item" onclick="openGlobalRestartScheduleModal();closeSystemMenu()" data-ui-ru="Расписание перезапуска потоков" data-ui-en="Stream restart schedule" data-ui-hr="Raspored ponovnog pokretanja tokova">Расписание перезапуска потоков</button>
</div>
</details>
<details class="system-submenu">
<summary data-ui-ru="Графика вещания" data-ui-en="Broadcast graphics" data-ui-hr="Grafika emitiranja" data-ui-de="Sendegrafik">Графика вещания</summary>
<div class="system-submenu-list">
<button class="system-menu-item" onclick="closeSystemMenu();openGraphicsModal('static')" data-ui-ru="Статические логотипы" data-ui-en="Static logos" data-ui-hr="Statični logotipi" data-ui-de="Statische Logos">Статические логотипы</button>
<button class="system-menu-item" onclick="closeSystemMenu();openGraphicsModal('animated')" data-ui-ru="Анимированные логотипы" data-ui-en="Animated logos" data-ui-hr="Animirani logotipi" data-ui-de="Animierte Logos">Анимированные логотипы</button>
<button class="system-menu-item" onclick="closeSystemMenu();openGraphicsModal('remove')" data-ui-ru="Удаление логотипа" data-ui-en="Logo removal" data-ui-hr="Uklanjanje logotipa" data-ui-de="Logo entfernen">Удаление логотипа</button>
<button class="system-menu-item" onclick="openTickerModal();closeSystemMenu()" data-ui-ru="Бегущая строка" data-ui-en="Scrolling ticker" data-ui-hr="Pokretni tekst" data-ui-de="Laufschrift">Бегущая строка</button>
</div>
</details>
<details class="system-submenu">
<summary data-ui-ru="Мониторинг и сеть" data-ui-en="Monitoring &amp; network" data-ui-hr="Nadzor i mreža">Мониторинг и сеть</summary>
<div class="system-submenu-list">
<button class="system-menu-item" onclick="openSystemLoadModal();closeSystemMenu()" data-i18n="systemLoad">System load</button>
<button class="system-menu-item" onclick="openNetworkModal();closeSystemMenu()" data-i18n="network">Network</button>
</div>
</details>
<details class="system-submenu">
<summary data-ui-ru="Доступ и интеграции" data-ui-en="Access &amp; integrations" data-ui-hr="Pristup i integracije">Доступ и интеграции</summary>
<div class="system-submenu-list">
<button class="system-menu-item" onclick="openLoginModal();closeSystemMenu()" data-i18n="user">User</button>
<button class="system-menu-item" onclick="openTelegramModal();closeSystemMenu()" data-i18n="telegram">Telegram API</button>
<button class="system-menu-item" onclick="openNewcamdModal();closeSystemMenu()">Newcamd</button>
<button class="system-menu-item" onclick="closeSystemMenu();openHardwareCiModal()" data-ui-ru="Аппаратные CI / CAM" data-ui-en="Hardware CI / CAM" data-ui-hr="Hardverski CI / CAM" data-ui-de="Hardware CI / CAM">Аппаратные CI / CAM</button>
<button class="system-menu-item" onclick="window.location.href='/oscam-mini';closeSystemMenu()">OSCam-mini</button>
</div>
</details>
<details class="system-submenu">
<summary data-ui-ru="Администрирование" data-ui-en="Administration" data-ui-hr="Administracija">Администрирование</summary>
<div class="system-submenu-list">
<button class="system-menu-item" onclick="openConfigTransferModal();closeSystemMenu()" data-ui-ru="Конфигурация" data-ui-en="Configuration" data-ui-hr="Konfiguracija">Конфигурация</button>

<button class="system-menu-item" onclick="openTileViewModal();closeSystemMenu()" data-ui-ru="Вид плиток" data-ui-en="Tile display" data-ui-hr="Prikaz pločica" data-ui-de="Kachelansicht">Вид плиток</button>
<button class="system-menu-item" id="dashboardThemeButton" onclick="toggleDashboardTheme()" aria-pressed="false" data-ui-ru="Светлая тема" data-ui-en="Light theme" data-ui-hr="Svijetla tema">Светлая тема</button>
<button class="system-menu-item" onclick="openAboutModal();closeSystemMenu()" data-i18n="about">About</button>
</div>
</details>
<details class="system-submenu">
<summary data-ui-ru="Дополнительные модули" data-ui-en="Additional modules" data-ui-hr="Dodatni moduli" data-ui-de="Zusatzmodule">Дополнительные модули</summary>
<div class="system-submenu-list">
<button class="system-menu-item" onclick="openBillingDiscoveryModal();closeSystemMenu()" data-ui-ru="Биллинг (Billing)" data-ui-en="Billing" data-ui-hr="Naplata (Billing)" data-ui-de="Abrechnung (Billing)">Billing</button>
</div>
</details>
<div class="system-menu-root-actions">
<button class="system-menu-item" id="checkReleaseButton" onclick="checkBinaryUpdates()" data-ui-ru="Проверка обновлений" data-ui-en="Check for updates" data-ui-hr="Provjeri ažuriranja" data-ui-de="Auf Updates prüfen">Проверка обновлений</button>
<button class="system-menu-item" id="installReleaseButton" hidden style="display:none;color:#9fe7b3" onclick="installBinaryUpdate()" data-ui-ru="Обновить программу" data-ui-en="Install update" data-ui-hr="Instaliraj ažuriranje" data-ui-de="Update installieren">Обновить программу</button>
<button class="system-menu-item restart-button" onclick="closeSystemMenu();restartProgram()" data-i18n="restartProgram">Restart</button>
<button class="system-menu-item" id="uninstallThisInstanceButton" onclick="closeSystemMenu();uninstallThisInstance()" data-ui-ru="Полностью удалить эту копию" data-ui-en="Fully uninstall this copy" data-ui-hr="Potpuno deinstaliraj ovu kopiju" data-ui-de="Diese Kopie vollständig deinstallieren">Полностью удалить эту копию</button>
<button class="system-menu-item logout-button" onclick="logoutPanel()" data-i18n="logout">Logout</button>
</div>
</div>
</details>
<aside id="binaryUpdateProgress" hidden role="status" aria-live="polite" data-phase="idle">
<button type="button" id="binaryUpdateClose" onclick="closeBinaryUpdateProgress()" aria-label="Закрыть уведомление" title="Закрыть уведомление"></button>
<div id="binaryUpdateProgressText" class="update-progress-label"></div>
<div class="update-progress-track"><div class="update-progress-fill"></div></div>
</aside>
<button class="button-secondary" onclick="openSubscribersModal()" data-i18n="subscribers">Subscribers</button>
<button class="button-secondary" onclick="openAddChannelModal()" data-i18n="addChannel">+ Add channel</button>
<button class="button-primary" onclick="openStreamModal()" data-i18n="addStream">+ Add stream</button>
</div>
</header>
<div class="container">
<div id="tiles" class="tile-grid"></div>
<div id="tileSearchEmpty" role="status" aria-live="polite" hidden
     data-ui-ru="Каналы не найдены" data-ui-en="No matching channels"
     data-ui-hr="Nema pronađenih kanala">Каналы не найдены</div>
<div id="modal" class="modal">
<div class="modal-content" id="modalContent"></div>
</div>
<script src="/preview/mpegts.min.js" defer></script>
<script src="/preview/hls.min.js" defer></script>
<script>
const dashboardThemeKey='dvbstreamer5-dashboard-theme';
let dashboardTheme='dark';
try{dashboardTheme=localStorage.getItem(dashboardThemeKey)==='light'?'light':'dark';}catch(_){}
document.documentElement.dataset.dashboardTheme=dashboardTheme;
function updateDashboardThemeButton(){
  const button=document.getElementById('dashboardThemeButton');
  if(!button)return;
  const light=dashboardTheme==='light';
  button.dataset.uiRu=light?'Тёмная тема':'Светлая тема';
  button.dataset.uiEn=light?'Dark theme':'Light theme';
  button.dataset.uiHr=light?'Tamna tema':'Svijetla tema';
  button.setAttribute('aria-pressed',String(light));
  button.textContent=light
    ? (language==='ru'?'Тёмная тема':language==='hr'?'Tamna tema':'Dark theme')
    : (language==='ru'?'Светлая тема':language==='hr'?'Svijetla tema':'Light theme');
}
function toggleDashboardTheme(){
  dashboardTheme=dashboardTheme==='light'?'dark':'light';
  document.documentElement.dataset.dashboardTheme=dashboardTheme;
  try{localStorage.setItem(dashboardThemeKey,dashboardTheme);}catch(_){}
  updateDashboardThemeButton();
  if (typeof qualityChart !== 'undefined' && qualityChart.streamId && qualityChart.lastData && typeof drawQualityChart === 'function') {
    drawQualityChart(qualityChart.lastData);
  }
}

// V601: optional Astra/Cesbo-inspired compact layout. Existing tiles stay
// selected by default, including on a fresh installation or browser profile.
const tileLayoutStorageKey='dvbstreamer5-tile-layout-v601';
let tileLayoutMode='standard';
try{
  if(localStorage.getItem(tileLayoutStorageKey)==='cesbo')tileLayoutMode='cesbo';
}catch(_){}
function tileLayoutText(ru,en,hr,de){
  return language==='ru'?ru:language==='hr'?hr:language==='de'?de:en;
}
function setTileLayoutMode(mode){
  if(mode!=='standard'&&mode!=='cesbo')return;
  tileLayoutMode=mode;
  try{localStorage.setItem(tileLayoutStorageKey,mode);}catch(_){}
  closeCesboTileMenu();
  lastTileStructureSignature='';
  render(true);
}
let cesboMenuTrigger=null;
function closeCesboTileMenu(restoreFocus=false){
  const previous=cesboMenuTrigger;
  if(previous)previous.setAttribute('aria-expanded','false');
  cesboMenuTrigger=null;
  document.getElementById('cesboTileMenu')?.remove();
  if(restoreFocus && previous && typeof previous.focus==='function')
    previous.focus();
}
function openCesboTileMenu(trigger){
  const tile=trigger?.closest('.tile[data-stream-id],.wisi-epg-tile');
  if(!tile||tileLayoutMode!=='cesbo')return;
  if(cesboMenuTrigger===trigger){closeCesboTileMenu();return;}
  closeCesboTileMenu();
  hideEpgHover();
  const isWisi=tile.classList.contains('wisi-epg-tile');
  const id=isWisi?tile.dataset.wisiOutputId:tile.dataset.streamId;
  const stream=isWisi?null:streamById(id);
  const out=isWisi?(state.epg_udp_outputs||[]).find(item=>String(item.id)===id):null;
  if(!isWisi&&!stream || isWisi&&!out)return;
  const popup=document.createElement('div');
  popup.id='cesboTileMenu';
  popup.className='cesbo-tile-menu-popup';
  popup.setAttribute('role','menu');
  popup.setAttribute('aria-label',tileLayoutText('Действия с каналом','Channel actions',
    'Radnje kanala','Kanalaktionen'));
  if(isWisi){
    const actions=[
      [out.enabled?'stop':'start',out.enabled?tileLayoutText('Стоп','Stop','Zaustavi','Stopp'):tileLayoutText('Старт','Start','Pokreni','Starten')],
      ['edit',tileLayoutText('Редактировать','Edit','Uredi','Bearbeiten')],
      ['autostart',out.auto_start?tileLayoutText('Отключить автостарт','Disable autostart','Isključi automatsko pokretanje','Autostart deaktivieren'):
        tileLayoutText('Включить автостарт','Enable autostart','Uključi automatsko pokretanje','Autostart aktivieren')]
    ];
    for(const [action,label] of actions){
      const button=document.createElement('button');
      button.type='button';
      button.textContent=label;
      button.setAttribute('role','menuitem');
      button.addEventListener('click',()=>{
        closeCesboTileMenu();
        if(action==='edit')void wisiEpgOpenTileEditor(id);
        else if(action==='autostart')void wisiEpgTileAction(id,'autostart',!out.auto_start,button);
        else void wisiEpgTileAction(id,action,null,button);
      });
      popup.appendChild(button);
    }
  }else{
    const running=!!stream.active||!!stream.stop_pending;
    const originalToggle=tile.querySelector('[data-role="stream-toggle"]');
    const actions=[
      ['toggle',originalToggle?.textContent||(running?t('stop'):t('start'))],
      ['edit',tileLayoutText('Редактировать','Edit','Uredi','Bearbeiten')],
      ['quality',tileLayoutText('График качества','Quality chart','Grafikon kvalitete','Qualitätsdiagramm')],
      ['copy',tileLayoutText('Копировать URL','Copy URL','Kopiraj URL','URL kopieren')],
      ['delete',tileLayoutText('Удалить','Delete','Izbriši','Löschen')]
    ];
    for(const [action,label] of actions){
      const button=document.createElement('button');
      button.type='button';
      button.textContent=label;
      button.dataset.streamAction=action;
      button.dataset.streamId=id;
      button.setAttribute('role','menuitem');
      if(action==='toggle')button.dataset.streamActive=running?'1':'0';
      popup.appendChild(button);
    }
  }
  popup.addEventListener('keydown',event=>{
    const buttons=Array.from(popup.querySelectorAll('button:not(:disabled)'));
    if(!buttons.length)return;
    const index=buttons.indexOf(document.activeElement);
    let next=-1;
    if(event.key==='ArrowDown')next=(index+1)%buttons.length;
    else if(event.key==='ArrowUp')next=(index<0?0:index-1+buttons.length)%buttons.length;
    else if(event.key==='Home')next=0;
    else if(event.key==='End')next=buttons.length-1;
    else if(event.key==='Escape'){
      event.preventDefault();
      event.stopPropagation();
      closeCesboTileMenu(true);
      return;
    }else if(event.key==='Tab'){
      closeCesboTileMenu();
      return;
    }
    if(next>=0){
      event.preventDefault();
      buttons[next].focus();
    }
  });
  document.body.appendChild(popup); // Not clipped by tile overflow.
  cesboMenuTrigger=trigger;
  trigger.setAttribute('aria-expanded','true');
  const rect=trigger.getBoundingClientRect();
  const width=popup.offsetWidth, height=popup.offsetHeight;
  const left=Math.max(8,Math.min(rect.right-width,window.innerWidth-width-8));
  const desiredTop=rect.bottom+4;
  const top=desiredTop+height<=window.innerHeight-8?desiredTop:
    Math.max(8,rect.top-height-4);
  popup.style.left=left+'px';
  popup.style.top=top+'px';
  popup.querySelector('button')?.focus();
}
document.addEventListener('click',event=>{
  const trigger=event.target.closest?.('[data-cesbo-menu-toggle]');
  if(trigger){
    event.preventDefault();
    event.stopPropagation();
    openCesboTileMenu(trigger);
    return;
  }
  if(!event.target.closest?.('#cesboTileMenu'))closeCesboTileMenu();
});
document.addEventListener('keydown',event=>{
  if(event.key==='Escape'&&cesboMenuTrigger){
    event.preventDefault();
    closeCesboTileMenu(true);
  }
});
window.addEventListener('resize',closeCesboTileMenu);
window.addEventListener('scroll',closeCesboTileMenu,true);

const tileVisibilityStorageKey='dvbstreamer5-tile-visible-v1';
const tileVisibilityFields=[
 ['status','Статус Online/Offline','Online/offline status','Status Online/Offline','Online-/Offline-Status'],
 ['uptime','Время работы','Uptime','Vrijeme rada','Laufzeit'],
 ['runtime','Состояние процесса','Runtime status','Status procesa','Prozessstatus'],
 ['badge','Тип выхода / CBR/VBR','Output mode / CBR/VBR','Vrsta izlaza / CBR/VBR','Ausgangstyp / CBR/VBR'],
 ['signal','Уровень сигнала','Signal level','Razina signala','Signalpegel'],
 ['quality','Качество сигнала','Signal quality','Kvaliteta signala','Signalqualität'],
 ['output','Выходной адрес','Output address','Izlazna adresa','Ausgangsadresse'],
 ['activeInput','Активный вход','Active input','Aktivni ulaz','Aktiver Eingang'],
 ['primary','Основной вход','Primary input','Primarni ulaz','Haupteingang'],
 ['backup','Резервный вход','Backup input','Rezervni ulaz','Reserveeingang'],
 ['sid','SID','SID','SID','SID'],
 ['frontend','Frontend','Frontend','Frontend','Frontend'],
 ['tuning','Настройка DVB','DVB tuning','DVB podešavanje','DVB-Abstimmung'],
 ['ca','Условный доступ (CA)','Conditional access (CA)','Uvjetni pristup (CA)','Zugangsberechtigung (CA)'],
 ['decode','Декодирование','Descrambling','Dekodiranje','Entschlüsselung'],
 ['bitrateIn','Входящий битрейт','Input bitrate','Ulazni bitrate','Eingangsbitrate'],
 ['bitrateOut','Исходящий битрейт','Output bitrate','Izlazni bitrate','Ausgangsbitrate']
];
let tileVisibility={};
try{
 const saved=JSON.parse(localStorage.getItem(tileVisibilityStorageKey)||'{}');
 if(saved && typeof saved==='object' && !Array.isArray(saved)){
   for(const [key] of tileVisibilityFields)if(typeof saved[key]==='boolean')tileVisibility[key]=saved[key];
 }
}catch(_){}
function tileVisibilityLabel(field){
 return language==='ru'?field[1]:language==='hr'?field[3]:language==='de'?field[4]:field[2];
}
function applyTileVisibility(tile){
 if(!tile)return;
 const set=(element,key)=>{
   if(element)element.style.display=tileVisibility[key]===false?'none':'';
 };
 set(tile.querySelector('[data-role="status-pill"]'),'status');
 set(tile.querySelector('[data-role="tile-uptime"]'),'uptime');
 set(tile.querySelector('[data-role="runtime-status"]'),'runtime');
 set(tile.querySelector('.tile-actions .badge'),'badge');
 const meters=tile.querySelectorAll('.dvb-meters .dvb-meter');
 set(meters[0],'signal');set(meters[1],'quality');
 const rows=tile.querySelectorAll('.info > .info-row');
 const keys=['output','activeInput','primary','backup','sid'];
 if(rows.length>=9){
   if(rows.length===11)keys.push('frontend','tuning');
   keys.push('ca','decode','bitrateIn','bitrateOut');
   rows.forEach((row,i)=>set(row,keys[i]));
 }
}
function applyTileVisibilityAll(){
 document.querySelectorAll('#tiles .tile').forEach(applyTileVisibility);
}
function setTileVisibility(key,visible){
 if(!tileVisibilityFields.some(field=>field[0]===key))return;
 tileVisibility[key]=!!visible;
 try{localStorage.setItem(tileVisibilityStorageKey,JSON.stringify(tileVisibility));}catch(_){}
 applyTileVisibilityAll();
}
function resetTileVisibility(){
 tileVisibility={};
 try{localStorage.removeItem(tileVisibilityStorageKey);}catch(_){}
 applyTileVisibilityAll();
 openTileViewModal();
}
function openTileViewModal(){
 const title=tileLayoutText('Вид плиток','Tile display','Prikaz pločica','Kachelansicht');
 const hint=tileLayoutText(
   'Выберите вид и отображаемые данные. Изменения применяются сразу и сохраняются в этом браузере.',
   'Choose the layout and visible details. Changes apply immediately and are saved in this browser.',
   'Odaberite prikaz i vidljive podatke. Promjene se odmah primjenjuju i spremaju u pregledniku.',
   'Layout und sichtbare Daten wählen. Änderungen gelten sofort und werden in diesem Browser gespeichert.');
 const reset=tileLayoutText('Показать всё (по умолчанию)','Show all (default)',
   'Prikaži sve (zadano)','Alles anzeigen (Standard)');
 const layoutTitle=tileLayoutText('Расположение плиток','Tile layout',
   'Raspored pločica','Kachellayout');
 const normal=tileLayoutText('Обычный вид (по умолчанию)','Standard (default)',
   'Standardni prikaz (zadano)','Standardansicht (Vorgabe)');
 const compact=tileLayoutText('Компактный вид Astra / Cesbo','Compact Astra / Cesbo view',
   'Kompaktni prikaz Astra / Cesbo','Kompakte Astra-/Cesbo-Ansicht');
 const rows=tileVisibilityFields.map(field=>
   '<label style="display:flex;align-items:center;gap:10px;padding:7px 0;cursor:pointer"><input type="checkbox" data-tile-visibility="'+field[0]+'" '+(tileVisibility[field[0]]===false?'':'checked')+'><span>'+tileVisibilityLabel(field)+'</span></label>'
 ).join('');
 const layout='<fieldset class="tile-layout-picker"><legend>'+layoutTitle+'</legend>'+
   '<label><input type="radio" name="tile-layout" data-tile-layout="standard" '+(tileLayoutMode==='standard'?'checked':'')+'><span>'+normal+'</span></label>'+
   '<label><input type="radio" name="tile-layout" data-tile-layout="cesbo" '+(tileLayoutMode==='cesbo'?'checked':'')+'><span>'+compact+'</span></label>'+
   '</fieldset>';
 openModal('<h2>'+title+'</h2><p>'+hint+'</p>'+layout+
   '<div style="display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));column-gap:22px;margin:12px 0">'+rows+'</div>'+
   '<button type="button" class="button-secondary" onclick="resetTileVisibility()">'+reset+'</button>');
 document.querySelectorAll('#modalContent input[data-tile-visibility]').forEach(input=>
   input.addEventListener('change',()=>setTileVisibility(input.dataset.tileVisibility,input.checked)));
 document.querySelectorAll('#modalContent input[data-tile-layout]').forEach(input=>
   input.addEventListener('change',()=>{if(input.checked)setTileLayoutMode(input.dataset.tileLayout);}));
}

const translations = {
  en: {
    subtitle:'Broadcast monitoring and stream control', total:'Total:', active:'Active:', network:'Network', system:'Menu', user:'User', addStream:'+ Add stream', addChannel:'+ Add channel',
    interfacesNotFound:'No interfaces found', output:'Output', activeInput:'Active input', primary:'Primary', backup:'Backup', sid:'SID', bitrateIn:'Bitrate In', payloadOut:'Payload Out', bitrateOut:'CBR Out', vbrOut:'Bitrate Out', status:'Status',
    online:'Online', backupOnline:'Backup', offline:'Offline', start:'Start', stop:'Stop', edit:'Edit', chart:'Chart', delete:'Delete stream', removeConfirm:'Delete stream',
    restartProgram:'Full program restart', restartConfirm:'Fully restart DVBStreamer5 service now?', restarting:'Restarting service...',
    networkLoad:'Network interface load', interface:'Interface', incoming:'Incoming', outgoing:'Outgoing', udpInputFilter:'Filter inbound UDP', close:'Close',
    about:'About', product:'Product', version:'Version', name:'Name', country:'Country', contactEmail:'Contact email', donate:'Donate', donateQr:'Donate QR code', donateWallet:'Telegram Wallet', cancel:'Cancel', save:'Save', userTitle:'User', telegram:'Telegram API', quality:'Stream quality', playlist:'VLC playlist', subscribers:'Subscribers', streams:'Streams', filtering:'Enable IP filtering', addSubscriber:'Add subscriber', primaryIp:'Primary IP', backupIp:'Backup IP', addedAt:'Added at', subscriberName:'Subscriber name', noSubscribers:'No subscribers added', noStreams:'No streams configured', enabled:'Enabled', disabled:'Disabled', exportSubscribers:'Export TXT', session:'Session', activeSession:'Online', offlineSession:'Offline', resetSession:'Reset', uptime:'Uptime', connectedFor:'Connected for', systemLoad:'System load', logout:'Logout', graphicsAdapters:'Graphics adapters', noGpu:'No GPU detected', unavailable:'N/A', memoryUsed:'Memory', satelliteCard:'Satellite card', satelliteInputs:'DVB adapters', satelliteNotSet:'Satellite not specified', networkStreams:'IPTV / network streams', cardActive:'active', logicalCores:'Logical CPU cores', gpuEngines:'GPU engines', appUsage:'DVBStreamer5 usage', totalUsage:'Entire system', busyLevels:'Load: green 0–39%, yellow 40–69%, orange 70–89%, red 90–100%', core:'Core', coreTraces:'CPU core lines', engineTraces:'GPU engine lines', cpuHostShare:'of host CPU capacity', showCharts:'Show charts', chart:'Chart', chartWindow:'Last 6 minutes · updated every 3 seconds', chartNow:'Now', gpuMemory:'GPU memory'
  },
  ru: {
    subtitle:'Мониторинг трансляций и управление потоками', total:'Всего:', active:'Активно:', network:'Сеть', system:'Меню', user:'Пользователь', addStream:'+ Добавить поток', addChannel:'+ Добавить канал',
    interfacesNotFound:'Интерфейсы не найдены', output:'Вывод', activeInput:'Активный вход', primary:'Основной', backup:'Резерв', sid:'SID', bitrateIn:'Bitrate In', payloadOut:'Payload Out', bitrateOut:'CBR Out', vbrOut:'Bitrate Out', status:'Статус',
    online:'Онлайн', backupOnline:'Резерв', offline:'Офлайн', start:'Старт', stop:'Стоп', edit:'Ред.', chart:'График', delete:'Удалить поток', removeConfirm:'Удалить поток',
    restartProgram:'Полный перезапуск программы', restartConfirm:'Полностью перезапустить DVBStreamer5 через systemd?', restarting:'Перезапуск программы...',
    networkLoad:'Загрузка сетевых интерфейсов', interface:'Интерфейс', incoming:'Входящий', outgoing:'Исходящий', udpInputFilter:'Фильтровать входящий UDP', close:'Закрыть',
    about:'О программе', product:'Программа', version:'Версия', name:'Имя', country:'Страна', contactEmail:'Эл. почта', donate:'Донат', donateQr:'QR-код доната', donateWallet:'Telegram-кошелёк', cancel:'Отмена', save:'Сохранить', userTitle:'Пользователь', telegram:'Telegram API', quality:'Качество потока', playlist:'Плейлист VLC', subscribers:'Абоненты', streams:'Потоки', filtering:'Включить фильтрацию по IP', addSubscriber:'Добавить абонента', primaryIp:'Основной IP', backupIp:'Резервный IP', addedAt:'Дата добавления', subscriberName:'Наименование абонента', noSubscribers:'Абоненты не добавлены', noStreams:'Потоки не настроены', enabled:'Включен', disabled:'Отключен', exportSubscribers:'Экспорт TXT', session:'Сессия', activeSession:'Онлайн', offlineSession:'Офлайн', resetSession:'Сбросить', uptime:'Время работы', connectedFor:'Подключён', systemLoad:'Нагрузка системы', logout:'Выйти', graphicsAdapters:'Видеокарты', noGpu:'GPU не обнаружены', unavailable:'н/д', memoryUsed:'Память', satelliteCard:'Спутниковая карта', satelliteInputs:'DVB-адаптеры', satelliteNotSet:'Спутник не указан', networkStreams:'IPTV / сетевые потоки', cardActive:'активно', logicalCores:'Логические ядра CPU', gpuEngines:'Блоки GPU', appUsage:'Нагрузка DVBStreamer5', totalUsage:'Вся система', busyLevels:'Загрузка: зелёный 0–39%, жёлтый 40–69%, оранжевый 70–89%, красный 90–100%', core:'Ядро', coreTraces:'Линии ядер CPU', engineTraces:'Линии блоков GPU', cpuHostShare:'от мощности CPU сервера', showCharts:'Показывать графики', chart:'График', chartWindow:'Последние 6 минут · обновление каждые 3 секунды', chartNow:'Сейчас', gpuMemory:'Память GPU'
  }
};
translations.hr = {
  "subtitle": "Nadzor emitiranja i upravljanje tokovima",
  "total": "Ukupno:",
  "active": "Aktivno:",
  "network": "Mreža",
  "system": "Izbornik",
  "user": "Korisnik",
  "addStream": "+ Dodaj tok",
  "addChannel": "+ Dodaj kanal",
  "interfacesNotFound": "Nisu pronađena sučelja",
  "output": "Izlaz",
  "activeInput": "Aktivni ulaz",
  "primary": "Primarni",
  "backup": "Rezerva",
  "sid": "SID",
  "bitrateIn": "Ulazni bitrate",
  "payloadOut": "Izlazni promet",
  "bitrateOut": "CBR izlaz",
  "vbrOut": "Izlazni bitrate",
  "status": "Status",
  "online": "Na mreži",
  "backupOnline": "Rezerva",
  "offline": "Izvan mreže",
  "start": "Pokreni",
  "stop": "Zaustavi",
  "edit": "Uredi",
  "chart": "Grafikon",
  "delete": "Izbriši tok",
  "removeConfirm": "Izbriši tok",
  "restartProgram": "Potpuno ponovno pokretanje programa",
  "restartConfirm": "Želite li ponovno pokrenuti uslugu DVBStreamer5?",
  "restarting": "Ponovno pokretanje usluge...",
  "networkLoad": "Opterećenje mrežnog sučelja",
  "interface": "Sučelje",
  "incoming": "Ulazno",
  "outgoing": "Izlazno",
  "udpInputFilter": "Filtriraj dolazni UDP",
  "close": "Zatvori",
  "about": "O programu",
  "product": "Proizvod",
  "version": "Verzija",
  "name": "Naziv",
  "country": "Država",
  "contactEmail": "Kontakt e-pošta",
  "donate": "Donacija",
  "donateQr": "QR kod za donaciju",
  "donateWallet": "Telegram novčanik",
  "cancel": "Odustani",
  "save": "Spremi",
  "userTitle": "Korisnik",
  "telegram": "Telegram API",
  "quality": "Kvaliteta toka",
  "playlist": "VLC popis za reprodukciju",
  "subscribers": "Pretplatnici",
  "streams": "Tokovi",
  "filtering": "Omogući IP filtriranje",
  "addSubscriber": "Dodaj pretplatnika",
  "primaryIp": "Primarna IP adresa",
  "backupIp": "Rezervna IP adresa",
  "addedAt": "Datum dodavanja",
  "subscriberName": "Naziv pretplatnika",
  "noSubscribers": "Nema dodanih pretplatnika",
  "noStreams": "Nema konfiguriranih tokova",
  "enabled": "Omogućeno",
  "disabled": "Onemogućeno",
  "exportSubscribers": "Izvezi TXT",
  "session": "Sesija",
  "activeSession": "Na mreži",
  "offlineSession": "Izvan mreže",
  "resetSession": "Ponovno postavi sesiju",
  "uptime": "Vrijeme rada",
  "connectedFor": "Povezan",
  "systemLoad": "Opterećenje sustava",
  "logout": "Odjava",
  "graphicsAdapters": "Grafičke kartice",
  "noGpu": "GPU nije pronađen",
  "unavailable": "Nije dostupno",
  "memoryUsed": "Memorija",
  "satelliteCard": "Satelitska kartica",
  "satelliteInputs": "DVB adapteri",
  "satelliteNotSet": "Satelit nije naveden",
  "networkStreams": "IPTV / mrežni tokovi",
  "cardActive": "aktivno",
  "showCharts": "Prikaži grafikone",
  "chart": "Grafikon",
  "chartWindow": "Zadnjih 6 minuta · osvježavanje svake 3 sekunde",
  "chartNow": "Sada",
  "gpuMemory": "GPU memorija",
  "logicalCores": "Logičke CPU jezgre",
  "gpuEngines": "GPU jedinice",
  "appUsage": "Opterećenje DVBStreamer5",
  "totalUsage": "Cijeli sustav",
  "busyLevels": "Opterećenje: zeleno 0–39%, žuto 40–69%, narančasto 70–89%, crveno 90–100%",
  "core": "Jezgra",
  "coreTraces": "Linije CPU jezgri",
  "engineTraces": "Linije GPU jedinica",
  "cpuHostShare": "ukupnog CPU kapaciteta poslužitelja",
  "connectionMonitoring": "Neregistrirane veze",
  "monitoringHint": "Vidljive su HTTP, HLS i SRT sesije; UDP primatelji se ne mogu otkriti.",
  "clientIp": "IP adresa klijenta",
  "protocol": "Protokol",
  "connections": "Veze",
  "actions": "Radnje",
  "addFromConnection": "Dodaj",
  "blockClient": "Blokiraj",
  "blockedIps": "Blokirane IP adrese",
  "unblockClient": "Deblokiraj",
  "noUnknownConnections": "Nema neregistriranih veza",
  "streamNumber": "Tok",
  "playlistSelectAll": "Odaberi sve",
  "playlistDeselectAll": "Poništi odabir",
  "playlistDownload": "Preuzmi VLC popis",
  "playlistNoSelection": "Odaberite barem jedan kanal",
  "playlistNoPlayableLinks": "Odabrani kanali nemaju poveznice za reprodukciju",
  "playlistChannels": "Kanali za popis",
  "playlistSelected": "Odabrano"
};
Object.assign(translations.en, {
  connectionMonitoring:'Unregistered connections',
  monitoringHint:'HTTP, HLS and SRT sessions are visible. UDP receivers cannot be detected.',
  clientIp:'Client IP',
  protocol:'Protocol',
  connections:'Connections',
  actions:'Actions',
  addFromConnection:'Add',
  blockClient:'Block',
  blockedIps:'Blocked IPs',
  unblockClient:'Unblock',
  noUnknownConnections:'No unregistered connections',
  streamNumber:'Stream',
  playlistSelectAll:'Select all',
  playlistDeselectAll:'Deselect all',
  playlistDownload:'Download VLC playlist',
  playlistNoSelection:'Select at least one channel for the playlist',
  playlistNoPlayableLinks:'The selected channels do not have VLC playback links',
  playlistChannels:'Channels for playlist',
  playlistSelected:'Selected'
});
Object.assign(translations.ru, {
  connectionMonitoring:'\u041d\u0435\u0437\u0430\u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0438\u0440\u043e\u0432\u0430\u043d\u043d\u044b\u0435 \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u044f',
  monitoringHint:'\u0412\u0438\u0434\u043d\u044b \u0441\u0435\u0441\u0441\u0438\u0438 HTTP, HLS \u0438 SRT. \u041f\u043e\u043b\u0443\u0447\u0430\u0442\u0435\u043b\u0435\u0439 UDP \u043e\u043f\u0440\u0435\u0434\u0435\u043b\u0438\u0442\u044c \u043d\u0435\u043b\u044c\u0437\u044f.',
  clientIp:'IP \u043a\u043b\u0438\u0435\u043d\u0442\u0430',
  protocol:'\u041f\u0440\u043e\u0442\u043e\u043a\u043e\u043b',
  connections:'\u041f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u044f',
  actions:'\u0414\u0435\u0439\u0441\u0442\u0432\u0438\u044f',
  addFromConnection:'\u0414\u043e\u0431\u0430\u0432\u0438\u0442\u044c',
  blockClient:'\u0417\u0430\u0431\u043b\u043e\u043a\u0438\u0440\u043e\u0432\u0430\u0442\u044c',
  blockedIps:'\u0417\u0430\u0431\u043b\u043e\u043a\u0438\u0440\u043e\u0432\u0430\u043d\u043d\u044b\u0435 IP',
  unblockClient:'\u0420\u0430\u0437\u0431\u043b\u043e\u043a\u0438\u0440\u043e\u0432\u0430\u0442\u044c',
  noUnknownConnections:'\u041d\u0435\u0437\u0430\u0440\u0435\u0433\u0438\u0441\u0442\u0440\u0438\u0440\u043e\u0432\u0430\u043d\u043d\u044b\u0445 \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u0439 \u043d\u0435\u0442',
  streamNumber:'\u041f\u043e\u0442\u043e\u043a',
  playlistSelectAll:'\u0412\u044b\u0431\u0440\u0430\u0442\u044c \u0432\u0441\u0435',
  playlistDeselectAll:'\u0421\u043d\u044f\u0442\u044c \u0432\u044b\u0431\u043e\u0440 \u0441\u043e \u0432\u0441\u0435\u0445',
  playlistDownload:'\u0421\u043a\u0430\u0447\u0430\u0442\u044c \u043f\u043b\u0435\u0439\u043b\u0438\u0441\u0442 VLC',
  playlistNoSelection:'\u0412\u044b\u0431\u0435\u0440\u0438\u0442\u0435 \u0445\u043e\u0442\u044f \u0431\u044b \u043e\u0434\u0438\u043d \u043a\u0430\u043d\u0430\u043b \u0434\u043b\u044f \u043f\u043b\u0435\u0439\u043b\u0438\u0441\u0442\u0430',
  playlistNoPlayableLinks:'\u0423 \u0432\u044b\u0431\u0440\u0430\u043d\u043d\u044b\u0445 \u043a\u0430\u043d\u0430\u043b\u043e\u0432 \u043d\u0435\u0442 VLC-\u0441\u0441\u044b\u043b\u043e\u043a \u0434\u043b\u044f \u0432\u043e\u0441\u043f\u0440\u043e\u0438\u0437\u0432\u0435\u0434\u0435\u043d\u0438\u044f',
  playlistChannels:'\u041a\u0430\u043d\u0430\u043b\u044b \u0434\u043b\u044f \u043f\u043b\u0435\u0439\u043b\u0438\u0441\u0442\u0430',
  playlistSelected:'\u0412\u044b\u0431\u0440\u0430\u043d\u043e'
});
// German localization with explicit translations and English fallback for technical terms.
translations.de = Object.assign({}, translations.en, {"subtitle":"Überwachung von Übertragungen und Streams","total":"Gesamt:","active":"Aktiv:","network":"Netzwerk","system":"Menü","user":"Benutzer","addStream":"+ Stream hinzufügen","addChannel":"+ Kanal hinzufügen","interfacesNotFound":"Keine Schnittstellen gefunden","output":"Ausgabe","activeInput":"Aktiver Eingang","primary":"Primär","backup":"Reserve","sid":"SID","bitrateIn":"Eingangsbitrate","payloadOut":"Nutzdaten-Ausgabe","bitrateOut":"CBR-Ausgabe","vbrOut":"Ausgangsbitrate","status":"Status","online":"Online","backupOnline":"Reserve","offline":"Offline","start":"Starten","stop":"Stoppen","edit":"Bearbeiten","chart":"Diagramm","delete":"Stream löschen","removeConfirm":"Stream löschen","restartProgram":"Programm vollständig neu starten","restartConfirm":"DVBStreamer5-Dienst vollständig neu starten?","restarting":"Dienst wird neu gestartet...","networkLoad":"Netzwerkschnittstellen-Auslastung","interface":"Schnittstelle","incoming":"Eingehend","outgoing":"Ausgehend","udpInputFilter":"Eingehendes UDP filtern","close":"Schließen","about":"Über","product":"Produkt","version":"Version","name":"Name","country":"Land","contactEmail":"Kontakt-E-Mail","donate":"Spenden","donateQr":"Spenden-QR-Code","donateWallet":"Telegram-Wallet","cancel":"Abbrechen","save":"Speichern","userTitle":"Benutzer","telegram":"Telegram API","quality":"Streamqualität","playlist":"VLC-Wiedergabeliste","subscribers":"Abonnenten","streams":"Streams","filtering":"IP-Filter aktivieren","addSubscriber":"Abonnenten hinzufügen","primaryIp":"Primäre IP","backupIp":"Reserve-IP","addedAt":"Hinzugefügt am","subscriberName":"Name des Abonnenten","noSubscribers":"Keine Abonnenten vorhanden","noStreams":"Keine Streams konfiguriert","enabled":"Aktiviert","disabled":"Deaktiviert","exportSubscribers":"TXT exportieren","session":"Sitzung","activeSession":"Online","offlineSession":"Offline","resetSession":"Zurücksetzen","uptime":"Laufzeit","connectedFor":"Verbunden seit","systemLoad":"Systemauslastung","logout":"Abmelden","graphicsAdapters":"Grafikadapter","noGpu":"Keine GPU gefunden","unavailable":"N/V","memoryUsed":"Speicher","satelliteCard":"Satellitenkarte","satelliteInputs":"DVB-Adapter","satelliteNotSet":"Satellit nicht angegeben","networkStreams":"IPTV / Netzwerkstreams","cardActive":"aktiv","logicalCores":"Logische CPU-Kerne","gpuEngines":"GPU-Einheiten","appUsage":"DVBStreamer5-Auslastung","totalUsage":"Gesamtsystem","busyLevels":"Auslastung: Grün 0–39 %, Gelb 40–69 %, Orange 70–89 %, Rot 90–100 %","core":"Kern","coreTraces":"CPU-Kernlinien","engineTraces":"GPU-Linien","cpuHostShare":"der CPU-Kapazität","showCharts":"Diagramme anzeigen","chartWindow":"Letzte 6 Minuten · Aktualisierung alle 3 Sekunden","chartNow":"Jetzt","gpuMemory":"GPU-Speicher","connectionMonitoring":"Nicht registrierte Verbindungen","monitoringHint":"HTTP-, HLS- und SRT-Sitzungen sichtbar. UDP-Empfänger lassen sich nicht erkennen.","clientIp":"Client-IP","protocol":"Protokoll","connections":"Verbindungen","actions":"Aktionen","addFromConnection":"Hinzufügen","blockClient":"Blockieren","blockedIps":"Blockierte IPs","unblockClient":"Entsperren","noUnknownConnections":"Keine nicht registrierten Verbindungen","streamNumber":"Stream","playlistSelectAll":"Alle auswählen","playlistDeselectAll":"Auswahl aufheben","playlistDownload":"VLC-Wiedergabeliste herunterladen","playlistNoSelection":"Mindestens einen Kanal auswählen","playlistNoPlayableLinks":"Keine VLC-Wiedergabelisten-Links vorhanden","playlistChannels":"Kanäle der Wiedergabeliste","playlistSelected":"Ausgewählt"});
const uiEnToDe = new Map(Object.entries({"Broadcast":"Übertragung","Configuration":"Konfiguration","Test":"Test","Replacement file":"Ersatzdatei","Backup":"Reserve","Primary":"Primär","Save":"Speichern","Cancel":"Abbrechen","Close":"Schließen","Edit":"Bearbeiten","Delete":"Löschen","Apply":"Anwenden","Reset":"Zurücksetzen","Enable":"Aktivieren","Disable":"Deaktivieren","Enabled":"Aktiviert","Disabled":"Deaktiviert","Status":"Status","Start":"Starten","Stop":"Stoppen","Loading...":"Wird geladen...","No streams configured":"Keine Streams konfiguriert","Stream quality":"Streamqualität","Stream":"Stream","Streams":"Streams","Network":"Netzwerk","System":"System","Menu":"Menü","User":"Benutzer","Users":"Benutzer","About":"Über","Language":"Sprache","Search":"Suche","Output":"Ausgabe","Output interface":"Ausgangsschnittstelle","Output formats":"Ausgabeformate","Player URL":"Player-URL","Transcoding":"Transkodierung","Stream settings":"Stream-Einstellungen","Add channel — DVB-S/S2":"Kanal hinzufügen — DVB-S/S2","HTTP preview":"HTTP-Vorschau","Input":"Eingang","Settings":"Einstellungen","Advanced settings":"Erweiterte Einstellungen","Connection":"Verbindung","Connections":"Verbindungen","Subscribers":"Abonnenten","Add subscriber":"Abonnenten hinzufügen","Add stream":"Stream hinzufügen","No matching channels":"Keine passenden Kanäle","Clear search":"Suche löschen","Search channel, device, IP, domain or subnet":"Kanal, Gerät, IP, Domain oder Subnetz suchen","No interfaces found":"Keine Schnittstellen gefunden","Online":"Online","Offline":"Offline","Active":"Aktiv","Inactive":"Inaktiv","Error":"Fehler","Warning":"Warnung","Success":"Erfolg","Full program restart":"Programm vollständig neu starten","System load":"Systemauslastung","Network interface load":"Netzwerkschnittstellen-Auslastung","Last successful update: ":"Letzte erfolgreiche Aktualisierung: ","Tile display":"Kachelanzeige","Show all (default)":"Alle anzeigen (Standard)","Dark theme":"Dunkles Design","Light theme":"Helles Design","Close notification":"Benachrichtigung schließen","Loading":"Wird geladen"}));
function translateEnglishToGerman(value) {
  const source = String(value ?? '');
  const parts = source.match(/^(\s*)([\s\S]*?)(\s*)$/);
  return parts ? parts[1] + (uiEnToDe.get(parts[2]) || parts[2]) + parts[3] : source;
}
function normalizeLanguage(value) {
  return ['ru', 'en', 'hr', 'de'].includes(value) ? value : 'en';
}
let language = normalizeLanguage(localStorage.getItem('dvbstreamer5-language') || 'en');
// DVBStreamer5: runtime localization for UI fragments that are generated dynamically.
// English mode keeps the numeric program version and appends " EN"
// to the displayed version in the About dialog.
const uiRuToEn = new Map([
  ['Пользователи Newcamd из OSCam-mini появляются здесь автоматически. Ручные CAM-клиенты можно настроить в System / Newcamd.', 'OSCam-mini Newcamd users appear here automatically. Manual CAM clients can be configured in System / Newcamd.'],
  ['Конфигурация', 'Configuration'],
  ['Тест', 'Test'],
  ['Файл замены', 'Replacement file'],
  ['Резерв', 'Backup'],
  ['Основной', 'Primary'],
  ['Временный HTTP MPEG-TS', 'Temporary HTTP MPEG-TS'],
  ['Не требуется', 'Not required'],
  ['Passthrough (без декодирования)', 'Passthrough (no decoding)'],
  ['Качество в норме', 'Quality is normal'],
  ['Поток остановлен', 'Stream stopped'],
  ['Нет входного битрейта при активном потоке', 'No input bitrate while the stream is active'],
  ['Выходной битрейт отклоняется от цели больше чем на 20%', 'Output bitrate differs from the target by more than 20%'],
  ['ДЕКОД: ОК', 'DECODE: OK'],
  ['ДЕКОД: НЕТ', 'DECODE: NO'],
  ['ДЕКОД: OFF', 'DECODE: OFF'],
  ['ОЖИДАНИЕ A/V ПАКЕТОВ', 'WAITING FOR A/V PACKETS'],
  ['Канал остановлен', 'Channel stopped'],
  ['Декодирование', 'Decoding'],
  ['Контроль по A/V PID, scrambling_control и валидному PES', 'Monitoring via A/V PID, scrambling_control and valid PES'],
  ['Контроль по A/V PID, scrambling_control и валидному PES на выходе.', 'Monitoring via A/V PID, scrambling_control and valid PES on output.'],
  ['Двойной клик — предпросмотр', 'Double-click — preview'],

  ['Работает', 'Running'],
  ['Остановлен', 'Stopped'],
  ['Стоп', 'Stop'],
  ['Старт', 'Start'],
  ['Ред.', 'Edit'],
  ['Удалить', 'Delete'],
  ['MPTS-выходы ещё не созданы', 'No MPTS outputs have been created yet'],
  ['Отдельный пакетный мультиплексор объединяет выбранные выходные SPTS в один MPEG-TS. PCR/PTS/DTS медиапакетов не переписываются; исходные PAT/PMT/SDT заменяются общей таблицей MPTS, null-пакеты отдельных каналов отбрасываются.',
   'A packet multiplexer combines the selected SPTS outputs into one MPEG-TS. Media packet PCR/PTS/DTS timestamps are not rewritten; the original PAT/PMT/SDT are replaced with common MPTS tables, and per-channel null packets are discarded.'],
  ['MPTS-выходы', 'MPTS outputs'],
  ['+ Добавить MPTS', '+ Add MPTS'],
  ['готов', 'ready'],
  ['ожидание PSI', 'waiting for PSI'],
  ['SID MPTS, 0 = автоматически', 'MPTS SID, 0 = automatic'],
  ['Сначала создайте каналы', 'Create channels first'],
  ['Редактирование MPTS', 'Edit MPTS'],
  ['Новый MPTS', 'New MPTS'],
  ['Имя', 'Name'],
  ['IP назначения', 'Destination IP'],
  ['Порт', 'Port'],
  ['Интерфейс выхода', 'Output interface'],
  ['Автозапуск MPTS', 'MPTS auto-start'],
  ['Каналы MPTS', 'MPTS channels'],
  ['SID = 0 означает автоматическую нумерацию от базового SID. Порядок сервисов соответствует порядку каналов в конфигурации.',
   'SID = 0 enables automatic numbering starting from the base SID. Service order follows the channel order in the configuration.'],
  ['Расширенные параметры PSI', 'Advanced PSI settings'],
  ['Базовый SID', 'Base SID'],
  ['Базовый PMT PID', 'Base PMT PID'],
  ['Назад', 'Back'],
  ['Выберите хотя бы один канал для MPTS', 'Select at least one channel for MPTS'],
  ['Укажите корректный IP и порт MPTS', 'Enter a valid MPTS IP address and port'],
  ['Не удалось сохранить MPTS', 'Failed to save MPTS'],
  ['Не удалось удалить MPTS', 'Failed to delete MPTS'],

  ['Лукомский Виталий', 'Vitaliy Lukomskiy'],
  ['Беларусь, г. Борисов', 'Belarus, Borisov'],
  ['Новый пароль', 'New password'],
  ['Оставьте пустым, чтобы не менять', 'Leave blank to keep the current password'],
  ['Имя сервера', 'Server name'],
  ['Порт web-интерфейса', 'Web interface port'],
  ['SRT для VPS/VDS', 'SRT for VPS/VDS'],
  ['Оптимизация SRT для VPS/VDS/контейнеров', 'SRT optimization for VPS/VDS/containers'],
  ['203.67: включает для всех SRT-входов и выходов latency 1500 ms, rcvlatency/peerlatency 1500 ms, SRT RX/TX buffers 16 MiB, FC 32768 пакетов и poll-timeout 2000 ms. Использовать на VPS/VDS с виртуальной сетью; на обычном LAN/физическом сервере оставлять выключенным.',
   '203.67: sets latency 1500 ms, rcvlatency/peerlatency 1500 ms, 16 MiB SRT RX/TX buffers, FC 32768 packets and poll-timeout 2000 ms for all SRT inputs and outputs. Use on VPS/VDS with virtual networking; leave disabled on a normal LAN/physical server.'],
  ['Отмена', 'Cancel'],
  ['Сохранить', 'Save'],

  ['свободен', 'free'],
  ['Параметры тюнера изменены. Выполните сканирование заново.', 'Tuner parameters changed. Run the scan again.'],
  ['Ошибка чтения DVB frontend', 'Failed to read DVB frontend'],
  ['Native Linux DVB frontend недоступен.', 'Native Linux DVB frontend is unavailable.'],
  ['DVB frontend не обнаружен в /dev/dvb.', 'No DVB frontend was found in /dev/dvb.'],
  ['Не удалось получить список DVB frontend', 'Failed to get the DVB frontend list'],
  ['Каналы не найдены. Проверьте частоту, Symbol Rate, поляризацию и уровень сигнала.', 'No channels found. Check frequency, symbol rate, polarization and signal level.'],
  ['Канал', 'Channel'],
  ['Провайдер', 'Provider'],
  ['Доступ', 'Access'],
  ['Кодированный канал (CA)', 'Encrypted channel (CA)'],
  ['PMT/PID ещё не получены', 'PMT/PID not received yet'],
  ['Открытый канал (FTA)', 'Free-to-air channel (FTA)'],
  ['КОД.', 'ENC.'],
  ['ПРОВ.', 'WAIT'],
  ['Ошибка сканирования DVB-S/S2', 'DVB-S/S2 scan failed'],
  ['Выберите хотя бы один канал.', 'Select at least one channel.'],
  ['Не удалось сохранить спутниковые каналы', 'Failed to save satellite channels'],
  ['Добавить канал — DVB-S/S2', 'Add channel — DVB-S/S2'],
  ['Сигнал', 'Signal'],
  ['Качество', 'Quality'],
  ['Частота, MHz', 'Frequency, MHz'],
  ['Поляризация', 'Polarization'],
  ['Стандарт', 'Standard'],
  ['Модуляция', 'Modulation'],
  ['Сканирование', 'Scanning'],
  ['Удерживать LOCK', 'Keep LOCK'],
  ['Поиск DVB frontend...', 'Searching for DVB frontend...'],
  ['Проверка native Linux DVB...', 'Checking native Linux DVB...'],
  ['Отключён', 'Disabled'],
  ['Авто', 'Auto'],
  ['мультисвитч', 'multiswitch'],
  ['прямой / DiSEqC', 'direct / DiSEqC'],
  ['Сканировать каналы', 'Scan channels'],
  ['Найдено:', 'Found:'],
  ['Нажмите «Сканировать каналы».', 'Click “Scan channels”.'],
  ['Выход', 'Output'],
  ['Первый UDP порт', 'First UDP port'],
  ['CBR bitrate, кбит/с', 'CBR bitrate, kbps'],
  ['Выходной интерфейс', 'Output interface'],
  ['Авто (системный маршрут)', 'Auto (system route)'],
  ['Автозапуск', 'Auto-start'],
  ['Запускать созданные каналы после перезапуска', 'Start created channels after restart'],
  ['Сохранить выбранные', 'Save selected'],

  ['Как основной', 'Same as primary'],
  ['Основной формат', 'Primary format'],
  ['Доп. формат', 'Additional format'],
  ['SRT режим', 'SRT mode'],
  ['Адрес выхода', 'Output address'],
  ['Интерфейс', 'Interface'],
  ['Основной интерфейс', 'Primary interface'],
  ['URL для плеера', 'Player URL'],
  ['Ссылка появится после сохранения', 'The URL will appear after saving'],
  ['Загрузка списка...', 'Loading list...'],
  ['Загруженных файлов нет', 'No uploaded files'],
  ['Выбрать ранее загруженный файл', 'Select a previously uploaded file'],
  ['Не удалось загрузить список файлов', 'Failed to load file list'],
  ['Не удалось удалить файл', 'Failed to delete file'],
  ['Выбранный файл удалён', 'Selected file deleted'],
  ['Ошибка удаления файла', 'File deletion error'],
  ['/path/to/replacement.ts или загрузите файл ниже', '/path/to/replacement.ts or upload a file below'],
  ['Загрузка...', 'Uploading...'],
  ['Не удалось загрузить файл', 'Failed to upload file'],
  ['Ошибка загрузки файла', 'File upload error'],
  ['native transcoder components are not available', 'native transcoder components are not available'],

  ['Редактирование трансляции', 'Edit stream'],
  ['Настройка трансляции', 'Stream settings'],
  ['Имя плитки', 'Tile name'],
  ['Входной URL (Основной)', 'Input URL (Primary)'],
  ['Интерфейс входа', 'Input interface'],
  ['Режим входа', 'Input mode'],
  ['Auto / все интерфейсы', 'Auto / all interfaces'],
  ['HTTP / HLS доступ', 'HTTP / HLS access'],
  ['Без ключа', 'No key'],
  ['Authorization или token', 'Authorization or token'],
  ['Bearer TOKEN / значение ключа', 'Bearer TOKEN / key value'],
  ['Ключ индивидуален для этого канала. Auto: URL *.m3u8 открывается как HLS, остальные HTTP/HTTPS URL — как single-request MPEG-TS. Для HLS без .m3u8 выбери режим HLS вручную. Для HTTP MPEG-TS ключ применяется к единственному запросу; для HLS — к manifest, variant playlist, сегментам и EXT-X-KEY. Если ключ уже находится в URL, оставь «Без ключа». Для Authorization указывай полное значение, например Bearer xxxxx.',
   'The key is configured per channel. Auto: *.m3u8 URLs are opened as HLS; other HTTP/HTTPS URLs are treated as single-request MPEG-TS. For HLS without .m3u8, select HLS mode manually. For HTTP MPEG-TS the key is applied to the single request; for HLS it is applied to the manifest, variant playlist, segments and EXT-X-KEY. If the key is already present in the URL, select “No key”. For Authorization, enter the complete value, for example Bearer xxxxx.'],
  ['Резерв / файл замены', 'Backup / replacement file'],
  ['URL резерва', 'Backup URL'],
  ['Зациклить файл замены', 'Loop replacement file'],
  ['Повторять до появления основного потока', 'Repeat until the primary stream returns'],
  ['Тестовая таблица', 'Test pattern'],
  ['Использовать вместо входных потоков', 'Use instead of input streams'],
  ['Интерфейс вывода', 'Output interface'],
  ['Выходные форматы', 'Output formats'],
  ['+ Добавить формат', '+ Add format'],
  ['SID входа', 'Input SID'],
  ['0 = автоопределение SID из PAT; значение 1–65535 = выбрать конкретный входной канал.', '0 = auto-detect SID from PAT; values 1–65535 select a specific input service.'],
  ['SID выхода', 'Output SID'],
  ['Имя Канала и Провайдер', 'Channel Name and Provider'],
  ['Target bitrate (кбит/с, для CBR)', 'Target bitrate (kbps, for CBR)'],
  ['Транскодирование', 'Transcoding'],
  ['Обрабатывать видео/аудио: транскодирование или независимый проброс оригинальных потоков', 'Process video/audio: transcode or independently pass through the original streams'],
  ['HLS архив (DVR)', 'HLS archive (DVR)'],
  ['Записывать архив', 'Record archive'],
  ['часов', 'hours'],
  ['Архив сохраняет HLS TS-сегменты на диск. Совместимые URL: /КАНАЛ/archive-UTC-ДЛИТЕЛЬНОСТЬ.m3u8, /КАНАЛ/rewind-СЕКУНДЫ.m3u8, /КАНАЛ/timeshift_rel-СЕКУНДЫ.m3u8, /КАНАЛ/timeshift_abs-UTC.m3u8.',
   'The archive stores HLS TS segments on disk. Compatible URLs: /CHANNEL/archive-UTC-DURATION.m3u8, /CHANNEL/rewind-SECONDS.m3u8, /CHANNEL/timeshift_rel-SECONDS.m3u8, /CHANNEL/timeshift_abs-UTC.m3u8.'],
  ['Параметры транскодирования', 'Transcoding settings'],
  ['Видео: H.264 транскодирование', 'Video: H.264 transcoding'],
  ['Видео: H.265 / HEVC транскодирование', 'Video: H.265 / HEVC transcoding'],
  ['Видео: H.265 / HEVC транскодирование (недоступно)', 'Video: H.265 / HEVC transcoding (unavailable)'],
  ['Видео: проброс оригинального потока', 'Video: pass through original stream'],
  ['Мультибитрейт HLS (ABR)', 'Multibitrate HLS (ABR)'],
  ['203.75: H.264 и H.265/HEVC поддерживают Auto/NVENC/Intel/CPU (x264/x265). При включённом Multibitrate и наличии HLS-выхода создаётся master.m3u8: основной профиль плюс до трёх более низких профилей. Для RTMP/YouTube HEVC не используется.',
   '203.75: H.264 and H.265/HEVC support Auto/NVENC/Intel/CPU (x264/x265). When Multibitrate is enabled and an HLS output exists, master.m3u8 is generated with the primary profile plus up to three lower renditions. HEVC is not used for RTMP/YouTube.'],
  ['Кодировщик: Auto (NVENC → QSV/VAAPI → CPU)', 'Encoder: Auto (NVENC → QSV/VAAPI → CPU)'],
  ['Кодировщик: NVIDIA NVENC', 'Encoder: NVIDIA NVENC'],
  ['Кодировщик: Intel Quick Sync / VA', 'Encoder: Intel Quick Sync / VA'],
  ['Кодировщик: CPU x264/x265', 'Encoder: CPU x264/x265'],
  ['3840×2160 (4K UHD)', '3840×2160 (4K UHD)'],
  ['3200×1800 (3K)', '3200×1800 (3K)'],
  ['2560×1440 (2K QHD)', '2560×1440 (2K QHD)'],
  ['1920×1080 (Full HD)', '1920×1080 (Full HD)'],
  ['1280×720 (HD)', '1280×720 (HD)'],
  ['1024×576 (SD 16:9, квадратный пиксель)', '1024×576 (SD 16:9, square pixel)'],
  ['720×576 (SD 16:9, анаморфный)', '720×576 (SD 16:9, anamorphic)'],
  ['720×576 (PAL SD, прежний режим)', '720×576 (PAL SD, legacy mode)'],
  ['кбит/с CBR', 'kbps CBR'],
  ['Аудио: проброс оригинальной дорожки', 'Audio: pass through original track'],
  ['Аудио: AAC-LC', 'Audio: AAC-LC'],
  ['Аудио: MP3', 'Audio: MP3'],
  ['аудио', 'audio'],
  ['202.79: H.264 поддерживает NVIDIA NVENC, Intel Quick Sync/VA и CPU x264. Auto: NVENC → Intel → x264. Интерлейс 576i/1080i деинтерлейсится YADIF по всем полям с сохранением 50 Гц движения; SPS/PPS повторяются на каждом IDR.',
   '202.79: H.264 supports NVIDIA NVENC, Intel Quick Sync/VA and CPU x264. Auto: NVENC → Intel → x264. Interlaced 576i/1080i is deinterlaced with YADIF over all fields while preserving 50 Hz motion; SPS/PPS are repeated on every IDR.'],
  ['Запускать после перезапуска программы', 'Start after program restart'],
  ['Включить CBR', 'Enable CBR'],
  ['CBR поддерживается для UDP, HTTP, HLS и SRT.', 'CBR is supported for UDP, HTTP, HLS and SRT.'],
  ['Включить Remap', 'Enable Remap'],
  ['Для MPEG-TS: SID входа 0 = автоопределение программы из PAT; ненулевой SID выбирает конкретный входной канал. SID выхода всегда задаётся отдельно и используется для Remap в PAT/PMT/SDT. V-PID и A-PID задают выходные PID.',
   'For MPEG-TS: input SID 0 auto-detects the program from PAT; a non-zero SID selects a specific input service. Output SID is always configured separately and is used for remapping in PAT/PMT/SDT. V-PID and A-PID define the output PIDs.'],

  ['Адрес для ссылки', 'Link address'],
  ['HLS порт', 'HLS port'],
  ['HTTP порт', 'HTTP port'],
  ['IP интерфейса или DNS', 'Interface IP or DNS'],
  ['RTP IP / мультикаст', 'RTP IP / multicast'],
  ['RTP порт', 'RTP port'],
  ['SRT сервер', 'SRT server'],
  ['SRT host для ссылки', 'SRT host for URL'],
  ['SRT порт', 'SRT port'],
  ['server.example.com или IP', 'server.example.com or IP'],
  ['0.0.0.0 для listener', '0.0.0.0 for listener'],
  ['RTSP сервер', 'RTSP server'],
  ['RTSP порт', 'RTSP port'],
  ['rtsp://server/app/name или IP сервера', 'rtsp://server/app/name or server IP'],
  ['xxxx-xxxx-xxxx-xxxx или rtmp://a.rtmp.youtube.com/live2/...', 'xxxx-xxxx-xxxx-xxxx or rtmp://a.rtmp.youtube.com/live2/...'],
  ['RTMP порт', 'RTMP port'],
  ['rtmp://server/app/key или server.example.com', 'rtmp://server/app/key or server.example.com'],
  ['Мультикаст / UDP IP', 'Multicast / UDP IP'],
  ['UDP порт', 'UDP port'],
  ['CBR MPEG-TS для HTTP/HLS/SRT: NULL stuffing + PAT/PMT/PCR; HTTP/SRT дополнительно синхронизируются по PCR.', 'CBR MPEG-TS for HTTP/HLS/SRT: NULL stuffing + PAT/PMT/PCR; HTTP/SRT are additionally synchronized to PCR.'],
  ['UDP CBR использует StableUdpOutput; UDP VBR следует входному битрейту.', 'UDP CBR uses StableUdpOutput; UDP VBR follows the input bitrate.'],
  ['CBR для этого типа выхода не применяется.', 'CBR does not apply to this output type.'],

  ['Месяц', 'Month'], ['Неделя', 'Week'], ['День', 'Day'], ['Пол дня', 'Half day'],
  ['5 часов', '5 hours'], ['1 час', '1 hour'], ['30 минут', '30 minutes'], ['10 минут', '10 minutes'], ['Минута', '1 minute'],
  ['Выкл', 'Off'], ['2 сек', '2 sec'], ['5 сек', '5 sec'], ['10 сек', '10 sec'], ['30 сек', '30 sec'],
  ['Качество потока', 'Stream quality'],
  ['Исходящий поток', 'Output stream'],
  ['Автообновление', 'Auto refresh'],
  ['Расшифровка', 'Legend'],
  ['Зеленый — входной bitrate по левой шкале Mbit/s.', 'Green — input bitrate on the left Mbit/s scale.'],
  ['Синий — bitrate выбранного исходящего потока по левой шкале Mbit/s.', 'Blue — bitrate of the selected output stream on the left Mbit/s scale.'],
  ['Оранжевые столбцы — количество входных CC-errors за интервал истории по правой шкале.', 'Orange bars — input CC errors per history interval on the right scale.'],
  ['Розовые столбцы — CC-errors общего выходного MPEG-TS до разветвления за интервал истории.', 'Pink bars — CC errors of the common output MPEG-TS before fan-out per history interval.'],
  ['CC-errors считаются по накопительным счетчикам между соседними точками истории; ошибки внутри 30-секундного интервала больше не теряются.', 'CC errors are calculated from cumulative counters between adjacent history points; errors within a 30-second interval are no longer lost.'],
  ['Клик по графику копирует картинку графика.', 'Click the chart to copy its image.'],
  ['Закрыть', 'Close'],
  ['Основной выход', 'Primary output'],
  ['Дополнительный выход', 'Additional output'],
  ['Поток', 'Stream'],
  ['История пока пустая. Данные появятся после нескольких обновлений состояния.', 'History is empty. Data will appear after several state updates.'],
  ['Нет данных', 'No data'],
  ['История собирается в памяти во время работы приложения.', 'History is collected in memory while the application is running.'],
  ['посл', 'last'], ['мин', 'min'], ['сред', 'avg'], ['макс', 'max'],
  ['За выбранный период входных и выходных CC-errors и других ошибок нет', 'No input/output CC errors or other errors were detected during the selected period'],
  ['Браузер не разрешил копировать картинку графика', 'The browser did not allow copying the chart image'],
  ['Браузер не поддерживает копирование картинки графика', 'The browser does not support copying the chart image'],
  ['Картинка графика скопирована в буфер обмена', 'Chart image copied to the clipboard'],
  ['Не удалось скопировать картинку графика', 'Failed to copy the chart image'],

  ['Ответ preview API должен содержать массив sources', 'The preview API response must contain a sources array'],
  ['Некорректный адрес HTTP-предпросмотра', 'Invalid HTTP preview address'],
  ['Адрес предпросмотра должен быть HTTP(S)', 'Preview address must use HTTP(S)'],
  ['Предпросмотр должен выдаваться веб-сервером TVStreammer (same-origin)', 'Preview must be served by the TVStreammer web server (same-origin)'],
  ['Браузер не поддерживает безопасный токен HTTP-предпросмотра', 'The browser does not support a secure HTTP preview token'],
  ['install() запускается только в браузере', 'install() can only run in a browser'],
  ['Для HLS необходима поддержка браузера или локальная hls.js.', 'HLS requires browser support or a local hls.js.'],
  ['Нажмите ▶ для запуска видео.', 'Press ▶ to start video.'],
  ['Поток остановлен: временный HTTP-предпросмотр недоступен.', 'Stream is stopped: temporary HTTP preview is unavailable.'],
  ['Временный HTTP-предпросмотр недоступен для этого канала.', 'Temporary HTTP preview is unavailable for this channel.'],
  ['Для HTTP MPEG-TS необходимы локальная mpegts.js и поддержка MediaSource.', 'HTTP MPEG-TS requires a local mpegts.js and MediaSource support.'],
  ['Проверьте кодеки канала и доступность новых видеокадров.', 'Check the channel codecs and availability of new video frames.'],
  ['Для спутникового MPEG-2/AC3 браузеру может потребоваться H.264/AAC-превью.', 'Satellite MPEG-2/AC3 may require an H.264/AAC preview for browser playback.'],
  ['HTTP-предпросмотр потока', 'HTTP stream preview'],
  ['Закрыть предпросмотр', 'Close preview'],
  ['HTTP-предпросмотр', 'HTTP preview'],
  ['Подключение к HTTP-потоку…', 'Connecting to HTTP stream…'],
  ['Имя абонента, IP адрес, Статус', 'Subscriber name, IP address, Status'],
  ['HD ПОТОКИ', 'HD STREAMS'],
  ['HD + SD ПОТОКИ', 'HD + SD STREAMS'],
  ['SD ПОТОКИ', 'SD STREAMS'],
  ['БЕЗ МЕТКИ HD/SD', 'WITHOUT HD/SD LABEL'],
  ['Нативный DVB-S/S2 frontend доступен только в Linux.', 'Native DVB-S/S2 frontend is available only on Linux.'],
  ['Выходной протокол', 'Output protocol'],
  ['Режим каналов транспондера', 'Transponder channel mode'],
  ['Формировать CBR MPEG-TS', 'Generate CBR MPEG-TS'],
  ['Глобально для всех выбранных каналов. OnDemand запускает поток и CAM только при HTTP/HLS клиенте; UDP/RTP/SRT/RTSP/RTMP не могут определить пассивного получателя.',
   'Applies to all selected channels. OnDemand starts the stream and CAM only when an HTTP/HLS client connects; UDP/RTP/SRT/RTSP/RTMP cannot detect a passive receiver.'],
  ['Первый RTP порт', 'First RTP port'],
  ['Первый SRT порт', 'First SRT port'],
  ['Первый RTSP порт', 'First RTSP port'],
  ['Предпросмотр должен выдаваться веб-сервером DVBStreamer (same-origin)', 'Preview must be served by the DVBStreamer web server (same-origin)']
]);


// Croatian locale strings used by the interface, modal fields, and runtime messages.
const uiEnToHr = new Map([
  [
    "Configuration",
    "Konfiguracija"
  ],
  [
    "Test",
    "Test"
  ],
  [
    "Replacement file",
    "Zamjenska datoteka"
  ],
  [
    "Backup",
    "Rezerva"
  ],
  [
    "Primary",
    "Primarni"
  ],
  [
    "Temporary HTTP MPEG-TS",
    "Privremeni HTTP MPEG-TS"
  ],
  [
    "Not required",
    "Nije potrebno"
  ],
  [
    "Passthrough (no decoding)",
    "Prosljeđivanje (bez dekodiranja)"
  ],
  [
    "Quality is normal",
    "Kvaliteta je u redu"
  ],
  [
    "Stream stopped",
    "Tok je zaustavljen"
  ],
  [
    "Channel stopped",
    "Kanal je zaustavljen"
  ],
  [
    "Decoding",
    "Dekodiranje"
  ],
  [
    "Double-click — preview",
    "Dvostruki klik — pregled"
  ],
  [
    "Double-click for preview",
    "Dvostruki klik za pregled"
  ],
  [
    "Running",
    "Pokrenuto"
  ],
  [
    "Stopped",
    "Zaustavljeno"
  ],
  [
    "Stop",
    "Zaustavi"
  ],
  [
    "Start",
    "Pokreni"
  ],
  [
    "Edit",
    "Uredi"
  ],
  [
    "Delete",
    "Izbriši"
  ],
  [
    "Delete stream",
    "Izbriši tok"
  ],
  [
    "Ready",
    "Spremno"
  ],
  [
    "ready",
    "spremno"
  ],
  [
    "waiting for PSI",
    "čeka se PSI"
  ],
  [
    "MPTS outputs",
    "MPTS izlazi"
  ],
  [
    "+ Add MPTS",
    "+ Dodaj MPTS"
  ],
  [
    "Edit MPTS",
    "Uredi MPTS"
  ],
  [
    "New MPTS",
    "Novi MPTS"
  ],
  [
    "Name",
    "Naziv"
  ],
  [
    "Destination IP",
    "Odredišna IP adresa"
  ],
  [
    "Port",
    "Port"
  ],
  [
    "Output interface",
    "Izlazno sučelje"
  ],
  [
    "MPTS auto-start",
    "Automatsko pokretanje MPTS-a"
  ],
  [
    "MPTS channels",
    "MPTS kanali"
  ],
  [
    "Advanced PSI settings",
    "Napredne PSI postavke"
  ],
  [
    "Base SID",
    "Osnovni SID"
  ],
  [
    "Base PMT PID",
    "Osnovni PMT PID"
  ],
  [
    "Back",
    "Natrag"
  ],
  [
    "Cancel",
    "Odustani"
  ],
  [
    "Save",
    "Spremi"
  ],
  [
    "Close",
    "Zatvori"
  ],
  [
    "New password",
    "Nova lozinka"
  ],
  [
    "Leave blank to keep the current password",
    "Ostavite prazno za zadržavanje postojeće lozinke"
  ],
  [
    "Server name",
    "Naziv poslužitelja"
  ],
  [
    "Web interface port",
    "Port web-sučelja"
  ],
  [
    "SRT for VPS/VDS",
    "SRT za VPS/VDS"
  ],
  [
    "SRT optimization for VPS/VDS/containers",
    "Optimizacija SRT-a za VPS/VDS/spremnike"
  ],
  [
    "Channel",
    "Kanal"
  ],
  [
    "Channels",
    "Kanali"
  ],
  [
    "Provider",
    "Pružatelj"
  ],
  [
    "Access",
    "Pristup"
  ],
  [
    "Encrypted channel (CA)",
    "Kodirani kanal (CA)"
  ],
  [
    "Free-to-air channel (FTA)",
    "Slobodni kanal (FTA)"
  ],
  [
    "Signal",
    "Signal"
  ],
  [
    "Quality",
    "Kvaliteta"
  ],
  [
    "Frequency, MHz",
    "Frekvencija, MHz"
  ],
  [
    "Polarization",
    "Polarizacija"
  ],
  [
    "Standard",
    "Standard"
  ],
  [
    "Modulation",
    "Modulacija"
  ],
  [
    "Scanning",
    "Skeniranje"
  ],
  [
    "Scan channels",
    "Skeniraj kanale"
  ],
  [
    "Keep LOCK",
    "Zadrži LOCK"
  ],
  [
    "Disabled",
    "Onemogućeno"
  ],
  [
    "Enabled",
    "Omogućeno"
  ],
  [
    "Enable",
    "Omogući"
  ],
  [
    "Auto",
    "Automatski"
  ],
  [
    "Off",
    "Isključeno"
  ],
  [
    "direct / DiSEqC",
    "izravno / DiSEqC"
  ],
  [
    "multiswitch",
    "multiswitch"
  ],
  [
    "Output",
    "Izlaz"
  ],
  [
    "First UDP port",
    "Prvi UDP port"
  ],
  [
    "First RTP port",
    "Prvi RTP port"
  ],
  [
    "First SRT port",
    "Prvi SRT port"
  ],
  [
    "First RTSP port",
    "Prvi RTSP port"
  ],
  [
    "CBR bitrate, kbps",
    "CBR bitrate, kb/s"
  ],
  [
    "Auto (system route)",
    "Automatski (sistemska ruta)"
  ],
  [
    "Auto / all interfaces",
    "Automatski / sva sučelja"
  ],
  [
    "Auto-start",
    "Automatsko pokretanje"
  ],
  [
    "Start created channels after restart",
    "Pokreni stvorene kanale nakon ponovnog pokretanja"
  ],
  [
    "Save selected",
    "Spremi odabrano"
  ],
  [
    "Same as primary",
    "Isto kao primarni"
  ],
  [
    "Primary format",
    "Primarni format"
  ],
  [
    "Additional format",
    "Dodatni format"
  ],
  [
    "SRT mode",
    "SRT način"
  ],
  [
    "Output address",
    "Izlazna adresa"
  ],
  [
    "Interface",
    "Sučelje"
  ],
  [
    "Primary interface",
    "Primarno sučelje"
  ],
  [
    "Player URL",
    "URL za reprodukciju"
  ],
  [
    "The URL will appear after saving",
    "URL će se prikazati nakon spremanja"
  ],
  [
    "Loading list...",
    "Učitavanje popisa..."
  ],
  [
    "Loading...",
    "Učitavanje..."
  ],
  [
    "No uploaded files",
    "Nema učitanih datoteka"
  ],
  [
    "Select a previously uploaded file",
    "Odaberi prethodno učitanu datoteku"
  ],
  [
    "Failed to load file list",
    "Učitavanje popisa datoteka nije uspjelo"
  ],
  [
    "Failed to delete file",
    "Brisanje datoteke nije uspjelo"
  ],
  [
    "Selected file deleted",
    "Odabrana datoteka je izbrisana"
  ],
  [
    "File deletion error",
    "Pogreška pri brisanju datoteke"
  ],
  [
    "Failed to upload file",
    "Učitavanje datoteke nije uspjelo"
  ],
  [
    "File upload error",
    "Pogreška pri učitavanju datoteke"
  ],
  [
    "Edit stream",
    "Uredi tok"
  ],
  [
    "Stream settings",
    "Postavke toka"
  ],
  [
    "Edit channel",
    "Uredi kanal"
  ],
  [
    "New channel",
    "Novi kanal"
  ],
  [
    "Tile name",
    "Naziv pločice"
  ],
  [
    "Input URL (Primary)",
    "Ulazni URL (primarni)"
  ],
  [
    "Input interface",
    "Ulazno sučelje"
  ],
  [
    "Input mode",
    "Način ulaza"
  ],
  [
    "HTTP / HLS access",
    "HTTP / HLS pristup"
  ],
  [
    "No key",
    "Bez ključa"
  ],
  [
    "Authorization or token",
    "Authorization ili token"
  ],
  [
    "Bearer TOKEN / key value",
    "Bearer TOKEN / vrijednost ključa"
  ],
  [
    "Backup / replacement file",
    "Rezerva / zamjenska datoteka"
  ],
  [
    "Backup URL",
    "Rezervni URL"
  ],
  [
    "Loop replacement file",
    "Ponovi zamjensku datoteku"
  ],
  [
    "Repeat until the primary stream returns",
    "Ponavljaj dok se primarni tok ne vrati"
  ],
  [
    "Test pattern",
    "Testni uzorak"
  ],
  [
    "Use instead of input streams",
    "Koristi umjesto ulaznih tokova"
  ],
  [
    "Output formats",
    "Izlazni formati"
  ],
  [
    "+ Add format",
    "+ Dodaj format"
  ],
  [
    "Input SID",
    "Ulazni SID"
  ],
  [
    "Output SID",
    "Izlazni SID"
  ],
  [
    "Channel Name and Provider",
    "Naziv kanala i pružatelj"
  ],
  [
    "Target bitrate (kbps, for CBR)",
    "Ciljni bitrate (kb/s, za CBR)"
  ],
  [
    "Transcoding",
    "Transkodiranje"
  ],
  [
    "Transcoding settings",
    "Postavke transkodiranja"
  ],
  [
    "Video and audio transcoding",
    "Transkodiranje videa i zvuka"
  ],
  [
    "Process video/audio: transcode or independently pass through the original streams",
    "Obradi video/zvuk: transkodiraj ili zasebno proslijedi izvorne tokove"
  ],
  [
    "HLS archive (DVR)",
    "HLS arhiva (DVR)"
  ],
  [
    "Record archive",
    "Snimaj arhivu"
  ],
  [
    "hours",
    "sati"
  ],
  [
    "hour",
    "sat"
  ],
  [
    "HLS container / encryption",
    "HLS spremnik / šifriranje"
  ],
  [
    "No encryption",
    "Bez šifriranja"
  ],
  [
    "Video codec",
    "Video kodek"
  ],
  [
    "Audio codec",
    "Audio kodek"
  ],
  [
    "Audio bitrate",
    "Bitrate zvuka"
  ],
  [
    "Video bitrate, kbps",
    "Video bitrate, kb/s"
  ],
  [
    "Encoder",
    "Koder"
  ],
  [
    "Resolution",
    "Razlučivost"
  ],
  [
    "Preset",
    "Predložak"
  ],
  [
    "Profile",
    "Profil"
  ],
  [
    "Level",
    "Razina"
  ],
  [
    "Keyframe interval measured in frames.",
    "Razmak ključnih kadrova izražen brojem kadrova."
  ],
  [
    "Deinterlace",
    "Uklanjanje ispreplitanja"
  ],
  [
    "Reference frames",
    "Referentni kadrovi"
  ],
  [
    "Pixel format",
    "Format piksela"
  ],
  [
    "Resize",
    "Promjena veličine"
  ],
  [
    "Output stream",
    "Izlazni tok"
  ],
  [
    "Stream",
    "Tok"
  ],
  [
    "Input",
    "Ulaz"
  ],
  [
    "Stream quality",
    "Kvaliteta toka"
  ],
  [
    "Auto refresh",
    "Automatsko osvježavanje"
  ],
  [
    "Legend",
    "Legenda"
  ],
  [
    "Month",
    "Mjesec"
  ],
  [
    "Week",
    "Tjedan"
  ],
  [
    "Day",
    "Dan"
  ],
  [
    "Half day",
    "Pola dana"
  ],
  [
    "5 hours",
    "5 sati"
  ],
  [
    "1 hour",
    "1 sat"
  ],
  [
    "30 minutes",
    "30 minuta"
  ],
  [
    "10 minutes",
    "10 minuta"
  ],
  [
    "1 minute",
    "1 minuta"
  ],
  [
    "2 sec",
    "2 s"
  ],
  [
    "5 sec",
    "5 s"
  ],
  [
    "10 sec",
    "10 s"
  ],
  [
    "30 sec",
    "30 s"
  ],
  [
    "Primary output",
    "Primarni izlaz"
  ],
  [
    "Additional output",
    "Dodatni izlaz"
  ],
  [
    "No data",
    "Nema podataka"
  ],
  [
    "Online",
    "Na mreži"
  ],
  [
    "Offline",
    "Izvan mreže"
  ],
  [
    "OnDemand",
    "Na zahtjev"
  ],
  [
    "Online / OnDemand",
    "Online / na zahtjev"
  ],
  [
    "Start after program restart",
    "Pokreni nakon ponovnog pokretanja programa"
  ],
  [
    "Enable CBR",
    "Omogući CBR"
  ],
  [
    "Enable Remap",
    "Omogući Remap"
  ],
  [
    "SID",
    "SID"
  ],
  [
    "Link address",
    "Adresa poveznice"
  ],
  [
    "HLS port",
    "HLS port"
  ],
  [
    "HTTP port",
    "HTTP port"
  ],
  [
    "SRT port",
    "SRT port"
  ],
  [
    "RTSP port",
    "RTSP port"
  ],
  [
    "RTMP port",
    "RTMP port"
  ],
  [
    "UDP port",
    "UDP port"
  ],
  [
    "SRT server",
    "SRT poslužitelj"
  ],
  [
    "RTSP server",
    "RTSP poslužitelj"
  ],
  [
    "Multicast / UDP IP",
    "Multicast / UDP IP"
  ],
  [
    "Output protocol",
    "Izlazni protokol"
  ],
  [
    "Transponder channel mode",
    "Način rada kanala transpondera"
  ],
  [
    "Generate CBR MPEG-TS",
    "Generiraj CBR MPEG-TS"
  ],
  [
    "User",
    "Korisnik"
  ],
  [
    "Users",
    "Korisnici"
  ],
  [
    "System",
    "Sustav"
  ],
  [
    "Network",
    "Mreža"
  ],
  [
    "Network interface load",
    "Opterećenje mrežnog sučelja"
  ],
  [
    "Unregistered connections",
    "Neregistrirane veze"
  ],
  [
    "Client IP",
    "IP adresa klijenta"
  ],
  [
    "Protocol",
    "Protokol"
  ],
  [
    "Connections",
    "Veze"
  ],
  [
    "Actions",
    "Radnje"
  ],
  [
    "Add",
    "Dodaj"
  ],
  [
    "Block",
    "Blokiraj"
  ],
  [
    "Unblock",
    "Deblokiraj"
  ],
  [
    "Blocked IPs",
    "Blokirane IP adrese"
  ],
  [
    "No unregistered connections",
    "Nema neregistriranih veza"
  ],
  [
    "VLC playlist",
    "VLC popis za reprodukciju"
  ],
  [
    "Subscribers",
    "Pretplatnici"
  ],
  [
    "Streams",
    "Tokovi"
  ],
  [
    "Add channel",
    "Dodaj kanal"
  ],
  [
    "+ Add channel",
    "+ Dodaj kanal"
  ],
  [
    "+ Add stream",
    "+ Dodaj tok"
  ],
  [
    "Primary IP",
    "Primarna IP adresa"
  ],
  [
    "Backup IP",
    "Rezervna IP adresa"
  ],
  [
    "Added at",
    "Datum dodavanja"
  ],
  [
    "Subscriber name",
    "Naziv pretplatnika"
  ],
  [
    "No subscribers added",
    "Nema dodanih pretplatnika"
  ],
  [
    "No streams configured",
    "Nema konfiguriranih tokova"
  ],
  [
    "Enable IP filtering",
    "Omogući IP filtriranje"
  ],
  [
    "Export TXT",
    "Izvezi TXT"
  ],
  [
    "Reset session",
    "Ponovno postavi sesiju"
  ],
  [
    "Session",
    "Sesija"
  ],
  [
    "Active",
    "Aktivno"
  ],
  [
    "Active:",
    "Aktivno:"
  ],
  [
    "Total:",
    "Ukupno:"
  ],
  [
    "Status",
    "Status"
  ],
  [
    "Bitrate In",
    "Ulazni bitrate"
  ],
  [
    "Bitrate Out",
    "Izlazni bitrate"
  ],
  [
    "CBR Out",
    "CBR izlaz"
  ],
  [
    "Restart",
    "Ponovno pokreni"
  ],
  [
    "Restarting service...",
    "Ponovno pokretanje usluge..."
  ],
  [
    "Full program restart",
    "Potpuno ponovno pokretanje programa"
  ],
  [
    "About",
    "O programu"
  ],
  [
    "Product",
    "Proizvod"
  ],
  [
    "Version",
    "Verzija"
  ],
  [
    "Country",
    "Država"
  ],
  [
    "Contact email",
    "Kontakt e-pošta"
  ],
  [
    "Donate",
    "Donacija"
  ],
  [
    "Donation QR code",
    "QR kod za donaciju"
  ],
  [
    "Telegram Wallet",
    "Telegram novčanik"
  ],
  [
    "Close preview",
    "Zatvori pregled"
  ],
  [
    "HTTP preview",
    "HTTP pregled"
  ],
  [
    "HTTP stream preview",
    "Pregled HTTP toka"
  ],
  [
    "Connecting to HTTP stream…",
    "Povezivanje s HTTP tokom…"
  ],
  [
    "No MPTS outputs have been created yet",
    "Još nema stvorenih MPTS izlaza"
  ],
  [
    "Select at least one channel for MPTS",
    "Odaberite barem jedan kanal za MPTS"
  ],
  [
    "Enter a valid MPTS IP address and port",
    "Unesite valjanu MPTS IP adresu i port"
  ],
  [
    "Failed to save MPTS",
    "Spremanje MPTS-a nije uspjelo"
  ],
  [
    "Failed to delete MPTS",
    "Brisanje MPTS-a nije uspjelo"
  ],
  [
    "Search",
    "Pretraži"
  ],
  [
    "Selected",
    "Odabrano"
  ],
  [
    "Found:",
    "Pronađeno:"
  ],
  [
    "Failed",
    "Neuspješno"
  ],
  [
    "Unavailable",
    "Nedostupno"
  ],
  [
    "Available",
    "Dostupno"
  ],
  [
    "yes",
    "da"
  ],
  [
    "no",
    "ne"
  ],
  [
    "none",
    "nema"
  ],
  [
    "waiting",
    "čekanje"
  ],
  [
    "Waiting for EIT…",
    "Čekanje EIT-a…"
  ],
  [
    "Now",
    "Sada"
  ],
  [
    "Next",
    "Sljedeće"
  ],
  [
    "Loading EPG…",
    "Učitavanje EPG-a…"
  ],
  [
    "EPG is disabled for this channel.",
    "EPG je isključen za ovaj kanal."
  ],
  [
    "EIT has not been received yet.",
    "EIT još nije primljen."
  ],
  [
    "Untitled",
    "Bez naslova"
  ],
  [
    "events",
    "događaja"
  ],
  [
    "Channel EPG",
    "EPG kanala"
  ],
  [
    "EPG days",
    "Dani EPG-a"
  ],
  [
    "Collect Now/Next and schedule from DVB EIT.",
    "Prikupljanje trenutne/sljedeće emisije i rasporeda iz DVB EIT-a."
  ],
  [
    "Keep 1–7 days of schedule.",
    "Čuvaj raspored za 1–7 dana."
  ],
  [
    "Click to configure",
    "Kliknite za postavke"
  ],
  [
    "Satellite / DVB-S/S2",
    "Satelit / DVB-S/S2"
  ],
  [
    "DVB-S/S2 tuner",
    "DVB-S/S2 tuner"
  ],
  [
    "Conditional Access / CAM",
    "Uvjetni pristup / CAM"
  ],
  [
    "Access mode",
    "Način pristupa"
  ],
  [
    "Select the client used for encrypted native DVB-S/S2.",
    "Odaberite klijenta za kodirani DVB-S/S2."
  ],
  [
    "DVB adapter number in /dev/dvb.",
    "Broj DVB adaptera u /dev/dvb."
  ],
  [
    "Frontend number inside the selected adapter.",
    "Broj frontenda unutar odabranog adaptera."
  ],
  [
    "Satellite transponder frequency.",
    "Frekvencija satelitskog transpondera."
  ],
  [
    "Symbol rate in ksym/s.",
    "Simbolička brzina u ksim/s."
  ],
  [
    "Horizontal or vertical.",
    "Horizontalna ili vertikalna."
  ],
  [
    "DVB-S or DVB-S2 delivery system.",
    "DVB-S ili DVB-S2 standard."
  ],
  [
    "Modulation type; use Auto when unknown.",
    "Vrsta modulacije; odaberite Auto ako je nepoznata."
  ],
  [
    "For example Auto, 3/4, 5/6.",
    "Na primjer Auto, 3/4, 5/6."
  ],
  [
    "-1 disables it; 0..7 selects the source.",
    "-1 isključuje; 0..7 odabire izvor."
  ],
  [
    "-1 for a normal transponder.",
    "-1 za obični transponder."
  ],
  [
    "Low-band LNB oscillator frequency.",
    "Frekvencija LNB oscilatora donjeg pojasa."
  ],
  [
    "High-band LNB oscillator frequency.",
    "Frekvencija LNB oscilatora gornjeg pojasa."
  ],
  [
    "Low/high band switching threshold.",
    "Prag prebacivanja između donjeg i gornjeg pojasa."
  ],
  [
    "Off, EN50494 or EN50607/JESS.",
    "Isključeno, EN50494 ili EN50607/JESS."
  ],
  [
    "SCR/UB number for the selected port.",
    "SCR/UB broj odabranog porta."
  ],
  [
    "User Band center frequency.",
    "Središnja frekvencija korisničkog pojasa."
  ],
  [
    "Unicable position/satellite selector.",
    "Unicable položaj / satelit."
  ],
  [
    "-1 disables the PIN.",
    "-1 isključuje PIN."
  ],
  [
    "FTA / no CAM",
    "FTA / bez CAM-a"
  ],
  [
    "FTA uses no CAM; iCAM uses native Newcamd; CI+ receives a descrambled TS from VDR.",
    "FTA ne koristi CAM; iCAM koristi Newcamd; CI+ prima dekodirani TS iz VDR-a."
  ],
  [
    "Channel number or VDR channel ID.",
    "Broj kanala ili VDR identifikator kanala."
  ],
  [
    "Address of the VDR/streamdev server.",
    "Adresa VDR/streamdev poslužitelja."
  ],
  [
    "streamdev HTTP port; normally 3000.",
    "HTTP port streamdev-a; obično 3000."
  ],
  [
    "Output codec or direct passthrough of the original video.",
    "Izlazni kodek ili izravno prosljeđivanje izvornog videa."
  ],
  [
    "Auto selects NVENC → QSV/VAAPI → CPU.",
    "Auto odabire NVENC → QSV/VAAPI → CPU."
  ],
  [
    "Output video size after scaling.",
    "Izlazna razlučivost nakon skaliranja."
  ],
  [
    "Target CBR for the video encoder.",
    "Ciljni CBR video kodera."
  ],
  [
    "Encoding speed versus image quality.",
    "Brzina kodiranja u odnosu na kvalitetu slike."
  ],
  [
    "H.264 profile; Auto is recommended by default.",
    "H.264 profil; preporučen je Auto."
  ],
  [
    "H.264 level limit for device compatibility.",
    "Ograničenje H.264 razine radi kompatibilnosti."
  ],
  [
    "Output stream frame rate.",
    "Broj kadrova u sekundi izlaznog toka."
  ],
  [
    "Deinterlace 576i/1080i before encoding.",
    "Uklanja ispreplitanje 576i/1080i prije kodiranja."
  ],
  [
    "Stored in config; live backends currently apply 0.",
    "Sprema se u konfiguraciju; trenutačno se koristi 0."
  ],
  [
    "0 = encoder default; maximum 4.",
    "0 = zadana postavka kodera; najviše 4."
  ],
  [
    "Stored in config; live zero-reorder currently keeps this Off.",
    "Sprema se u konfiguraciju; trenutačno je isključeno."
  ],
  [
    "Adaptive quantization strength from 1 to 15.",
    "Jačina adaptivne kvantizacije od 1 do 15."
  ],
  [
    "The current native pipeline uses YUV 4:2:0.",
    "Trenutačni native pipeline koristi YUV 4:2:0."
  ],
  [
    "Scale to the selected output resolution.",
    "Skaliranje na odabranu izlaznu razlučivost."
  ],
  [
    "Copy preserves the original audio without re-encoding.",
    "Copy prosljeđuje izvorni zvuk bez ponovnog kodiranja."
  ],
  [
    "Used only when audio is being re-encoded.",
    "Koristi se samo pri ponovnom kodiranju zvuka."
  ],
  [
    "Creates master.m3u8 and additional quality renditions.",
    "Stvara master.m3u8 i dodatne profile kvalitete."
  ],
  [
    "Multibitrate",
    "Višestruki bitrate"
  ],
  [
    "Available:",
    "Dostupno:"
  ],
  [
    "Unavailable:",
    "Nedostupno:"
  ],
  [
    "OnDemand: starts for the first HTTP/HLS client and stops when idle; use Online for UDP/RTP/SRT/RTSP/RTMP.",
    "OnDemand: pokreće se s prvim HTTP/HLS klijentom i zaustavlja bez klijenata; koristite Online za UDP/RTP/SRT/RTSP/RTMP."
  ],
  [
    "CMAF: init.mp4/.m4s with EXT-X-MAP; SAMPLE-AES supports TS/CMAF; AES-128 only MPEG-TS.",
    "CMAF: init.mp4/.m4s uz EXT-X-MAP; SAMPLE-AES podržava TS/CMAF; AES-128 samo MPEG-TS."
  ],
  [
    "CBR is supported for UDP, HTTP, HLS and SRT.",
    "CBR je podržan za UDP, HTTP, HLS i SRT."
  ],
  [
    "Control Panel",
    "Upravljačka ploča"
  ],
  [
    "Broadcast monitoring and stream control",
    "Nadzor emitiranja i upravljanje tokovima"
  ],
  [
    "Select all",
    "Odaberi sve"
  ],
  [
    "Deselect all",
    "Poništi odabir"
  ],
  [
    "Download VLC playlist",
    "Preuzmi VLC popis za reprodukciju"
  ],
  [
    "Select at least one channel for the playlist",
    "Odaberite barem jedan kanal za popis"
  ],
  [
    "The selected channels do not have VLC playback links",
    "Odabrani kanali nemaju VLC poveznice"
  ],
  [
    "Channels for playlist",
    "Kanali za popis za reprodukciju"
  ],
  [
    "No interfaces found",
    "Nisu pronađena sučelja"
  ],
  [
    "Incoming",
    "Ulazno"
  ],
  [
    "Outgoing",
    "Izlazno"
  ],
  [
    "Filter inbound UDP",
    "Filtriraj dolazni UDP"
  ]
]);


// Additional Croatian phrases: diagnostics, protocols, charts, and detailed help.
for (const [english, croatian] of [
  [
    "OSCam-mini Newcamd users appear here automatically. Manual CAM clients can be configured in System / Newcamd.",
    "Korisnici OSCam-mini Newcamd pojavljuju se ovdje automatski. Ručni CAM klijenti postavljaju se u Sustav / Newcamd."
  ],
  [
    "No input bitrate while the stream is active",
    "Nema ulaznog bitratea dok je tok aktivan"
  ],
  [
    "Output bitrate differs from the target by more than 20%",
    "Izlazni bitrate odstupa od cilja za više od 20 %"
  ],
  [
    "DECODE: OK",
    "DEKODIRANJE: U REDU"
  ],
  [
    "DECODE: NO",
    "DEKODIRANJE: NE"
  ],
  [
    "DECODE: OFF",
    "DEKODIRANJE: ISKLJ."
  ],
  [
    "WAITING FOR A/V PACKETS",
    "ČEKANJE A/V PAKETA"
  ],
  [
    "Monitoring via A/V PID, scrambling_control and valid PES",
    "Nadzor putem A/V PID-a, scrambling_control i valjanog PES-a"
  ],
  [
    "Monitoring via A/V PID, scrambling_control and valid PES on output.",
    "Nadzor izlaza putem A/V PID-a, scrambling_control i valjanog PES-a."
  ],
  [
    "A packet multiplexer combines the selected SPTS outputs into one MPEG-TS. Media packet PCR/PTS/DTS timestamps are not rewritten; the original PAT/PMT/SDT are replaced with common MPTS tables, and per-channel null packets are discarded.",
    "Paketni multiplekser spaja odabrane SPTS izlaze u jedan MPEG-TS. PCR/PTS/DTS se ne mijenjaju; PAT/PMT/SDT zamjenjuju se zajedničkim MPTS tablicama, a prazni paketi odbacuju."
  ],
  [
    "MPTS SID, 0 = automatic",
    "MPTS SID, 0 = automatski"
  ],
  [
    "Create channels first",
    "Najprije stvorite kanale"
  ],
  [
    "SID = 0 enables automatic numbering starting from the base SID. Service order follows the channel order in the configuration.",
    "SID = 0 omogućuje automatsko numeriranje od osnovnog SID-a. Redoslijed usluga slijedi redoslijed kanala."
  ],
  [
    "free",
    "slobodno"
  ],
  [
    "Tuner parameters changed. Run the scan again.",
    "Postavke tunera su promijenjene. Ponovno pokrenite skeniranje."
  ],
  [
    "Failed to read DVB frontend",
    "Čitanje DVB frontenda nije uspjelo"
  ],
  [
    "Native Linux DVB frontend is unavailable.",
    "Native Linux DVB frontend nije dostupan."
  ],
  [
    "Native Linux DVB is unavailable on this host.",
    "Native Linux DVB nije dostupan na ovom računalu."
  ],
  [
    "No DVB frontend was found in /dev/dvb.",
    "U /dev/dvb nije pronađen DVB frontend."
  ],
  [
    "Failed to get the DVB frontend list",
    "Dohvat popisa DVB frontenda nije uspio"
  ],
  [
    "No channels found. Check frequency, symbol rate, polarization and signal level.",
    "Nisu pronađeni kanali. Provjerite frekvenciju, simboličku brzinu, polarizaciju i signal."
  ],
  [
    "PMT/PID not received yet",
    "PMT/PID još nije primljen"
  ],
  [
    "ENC.",
    "KOD."
  ],
  [
    "WAIT",
    "ČEKA"
  ],
  [
    "DVB-S/S2 scan failed",
    "DVB-S/S2 skeniranje nije uspjelo"
  ],
  [
    "Select at least one channel.",
    "Odaberite barem jedan kanal."
  ],
  [
    "Failed to save satellite channels",
    "Spremanje satelitskih kanala nije uspjelo"
  ],
  [
    "Add channel — DVB-S/S2",
    "Dodaj kanal — DVB-S/S2"
  ],
  [
    "Searching for DVB frontend...",
    "Traženje DVB frontenda..."
  ],
  [
    "Checking native Linux DVB...",
    "Provjera native Linux DVB-a..."
  ],
  [
    "Click “Scan channels”.",
    "Kliknite „Skeniraj kanale”."
  ],
  [
    "/path/to/replacement.ts or upload a file below",
    "/putanja/do/zamjene.ts ili učitajte datoteku"
  ],
  [
    "Uploading...",
    "Učitavanje..."
  ],
  [
    "native transcoder components are not available",
    "Native komponente transkodera nisu dostupne"
  ],
  [
    "The key is configured per channel. Auto: *.m3u8 URLs are opened as HLS; other HTTP/HTTPS URLs are treated as single-request MPEG-TS. For HLS without .m3u8, select HLS mode manually. For HTTP MPEG-TS the key is applied to the single request; for HLS it is applied to the manifest, variant playlist, segments and EXT-X-KEY. If the key is already present in the URL, select “No key”. For Authorization, enter the complete value, for example Bearer xxxxx.",
    "Ključ se postavlja za svaki kanal. Auto: *.m3u8 otvara se kao HLS, ostali HTTP/HTTPS kao MPEG-TS. Za HLS bez nastavka .m3u8 ručno odaberite HLS. Ključ se primjenjuje na HTTP zahtjev ili HLS manifest, popise, segmente i EXT-X-KEY. Ako URL već sadrži ključ, odaberite „Bez ključa”. Za Authorization unesite puni oblik, npr. Bearer xxxxx."
  ],
  [
    "0 = auto-detect SID from PAT; values 1–65535 select a specific input service.",
    "0 = automatski SID iz PAT-a; vrijednosti 1–65535 odabiru određenu ulaznu uslugu."
  ],
  [
    "The archive stores HLS TS segments on disk. Compatible URLs: /CHANNEL/archive-UTC-DURATION.m3u8, /CHANNEL/rewind-SECONDS.m3u8, /CHANNEL/timeshift_rel-SECONDS.m3u8, /CHANNEL/timeshift_abs-UTC.m3u8.",
    "Arhiva sprema HLS TS segmente na disk. URL-ovi: /CHANNEL/archive-UTC-DURATION.m3u8, /CHANNEL/rewind-SECONDS.m3u8, /CHANNEL/timeshift_rel-SECONDS.m3u8, /CHANNEL/timeshift_abs-UTC.m3u8."
  ],
  [
    "Video: H.264 transcoding",
    "Video: H.264 transkodiranje"
  ],
  [
    "Video: H.265 / HEVC transcoding",
    "Video: H.265 / HEVC transkodiranje"
  ],
  [
    "Video: H.265 / HEVC transcoding (unavailable)",
    "Video: H.265 / HEVC transkodiranje (nedostupno)"
  ],
  [
    "Video: pass through original stream",
    "Video: proslijedi izvorni tok"
  ],
  [
    "Multibitrate HLS (ABR)",
    "Višestruki bitrate HLS (ABR)"
  ],
  [
    "Encoder: Auto (NVENC → QSV/VAAPI → CPU)",
    "Koder: Auto (NVENC → QSV/VAAPI → CPU)"
  ],
  [
    "Encoder: NVIDIA NVENC",
    "Koder: NVIDIA NVENC"
  ],
  [
    "Encoder: Intel Quick Sync / VA",
    "Koder: Intel Quick Sync / VA"
  ],
  [
    "Encoder: CPU x264/x265",
    "Koder: CPU x264/x265"
  ],
  [
    "kbps CBR",
    "kb/s CBR"
  ],
  [
    "Audio: pass through original track",
    "Zvuk: proslijedi izvornu stazu"
  ],
  [
    "Audio: AAC-LC",
    "Zvuk: AAC-LC"
  ],
  [
    "Audio: MP3",
    "Zvuk: MP3"
  ],
  [
    "audio",
    "zvuk"
  ],
  [
    "1024×576 (SD 16:9, square pixel)",
    "1024×576 (SD 16:9, kvadratni piksel)"
  ],
  [
    "720×576 (SD 16:9, anamorphic)",
    "720×576 (SD 16:9, anamorfno)"
  ],
  [
    "720×576 (PAL SD, legacy mode)",
    "720×576 (PAL SD, stari način)"
  ],
  [
    "For MPEG-TS: input SID 0 auto-detects the program from PAT; a non-zero SID selects a specific input service. Output SID is always configured separately and is used for remapping in PAT/PMT/SDT. V-PID and A-PID define the output PIDs.",
    "Za MPEG-TS: ulazni SID 0 automatski odabire uslugu iz PAT-a, a drugi SID bira određenu uslugu. Izlazni SID postavlja se zasebno za PAT/PMT/SDT. V-PID i A-PID određuju izlazne PID-ove."
  ],
  [
    "Interface IP or DNS",
    "IP sučelja ili DNS"
  ],
  [
    "RTP IP / multicast",
    "RTP IP / multicast"
  ],
  [
    "RTP port",
    "RTP port"
  ],
  [
    "SRT host for URL",
    "SRT host za URL"
  ],
  [
    "server.example.com or IP",
    "server.example.com ili IP"
  ],
  [
    "0.0.0.0 for listener",
    "0.0.0.0 za listener"
  ],
  [
    "rtsp://server/app/name or server IP",
    "rtsp://server/app/name ili IP poslužitelja"
  ],
  [
    "xxxx-xxxx-xxxx-xxxx or rtmp://a.rtmp.youtube.com/live2/...",
    "xxxx-xxxx-xxxx-xxxx ili rtmp://a.rtmp.youtube.com/live2/..."
  ],
  [
    "rtmp://server/app/key or server.example.com",
    "rtmp://server/app/key ili server.example.com"
  ],
  [
    "CBR MPEG-TS for HTTP/HLS/SRT: NULL stuffing + PAT/PMT/PCR; HTTP/SRT are additionally synchronized to PCR.",
    "CBR MPEG-TS za HTTP/HLS/SRT: NULL paketi + PAT/PMT/PCR; HTTP/SRT dodatno se sinkronizira prema PCR-u."
  ],
  [
    "UDP CBR uses StableUdpOutput; UDP VBR follows the input bitrate.",
    "UDP CBR koristi StableUdpOutput; UDP VBR slijedi ulazni bitrate."
  ],
  [
    "CBR does not apply to this output type.",
    "CBR se ne primjenjuje na ovu vrstu izlaza."
  ],
  [
    "Green — input bitrate on the left Mbit/s scale.",
    "Zeleno — ulazni bitrate na lijevoj skali Mbit/s."
  ],
  [
    "Blue — bitrate of the selected output stream on the left Mbit/s scale.",
    "Plavo — bitrate odabranog izlaznog toka na lijevoj skali Mbit/s."
  ],
  [
    "Orange bars — input CC errors per history interval on the right scale.",
    "Narančasti stupci — ulazne CC pogreške na desnoj skali."
  ],
  [
    "Pink bars — CC errors of the common output MPEG-TS before fan-out per history interval.",
    "Ružičasti stupci — CC pogreške zajedničkog izlaznog MPEG-TS-a prije grananja."
  ],
  [
    "CC errors are calculated from cumulative counters between adjacent history points; errors within a 30-second interval are no longer lost.",
    "CC pogreške računaju se iz kumulativnih brojača između povijesnih točaka; pogreške u intervalu od 30 s ne gube se."
  ],
  [
    "Click the chart to copy its image.",
    "Kliknite grafikon za kopiranje slike."
  ],
  [
    "History is empty. Data will appear after several state updates.",
    "Povijest je prazna. Podaci će se pojaviti nakon nekoliko osvježavanja."
  ],
  [
    "History is collected in memory while the application is running.",
    "Povijest se prikuplja u memoriji tijekom rada aplikacije."
  ],
  [
    "last",
    "zadnje"
  ],
  [
    "min",
    "min"
  ],
  [
    "avg",
    "prosjek"
  ],
  [
    "max",
    "maks."
  ],
  [
    "No input/output CC errors or other errors were detected during the selected period",
    "U odabranom razdoblju nema ulaznih/izlaznih CC ni drugih pogrešaka"
  ],
  [
    "The browser did not allow copying the chart image",
    "Preglednik nije dopustio kopiranje grafikona"
  ],
  [
    "The browser does not support copying the chart image",
    "Preglednik ne podržava kopiranje slike grafikona"
  ],
  [
    "Chart image copied to the clipboard",
    "Slika grafikona kopirana je u međuspremnik"
  ],
  [
    "Failed to copy the chart image",
    "Kopiranje slike grafikona nije uspjelo"
  ],
  [
    "The preview API response must contain a sources array",
    "Odgovor API-ja za pregled mora sadržavati polje izvora"
  ],
  [
    "Invalid HTTP preview address",
    "Nevaljana HTTP adresa pregleda"
  ],
  [
    "Preview address must use HTTP(S)",
    "Adresa pregleda mora koristiti HTTP(S)"
  ],
  [
    "Preview must be served by the TVStreammer web server (same-origin)",
    "Pregled mora pružati TVStreammer web-poslužitelj (isti izvor)"
  ],
  [
    "Preview must be served by the DVBStreamer web server (same-origin)",
    "Pregled mora pružati DVBStreamer web-poslužitelj (isti izvor)"
  ],
  [
    "The browser does not support a secure HTTP preview token",
    "Preglednik ne podržava sigurni token HTTP pregleda"
  ],
  [
    "install() can only run in a browser",
    "install() se može pokrenuti samo u pregledniku"
  ],
  [
    "HLS requires browser support or a local hls.js.",
    "HLS zahtijeva podršku preglednika ili lokalni hls.js."
  ],
  [
    "Press ▶ to start video.",
    "Pritisnite ▶ za pokretanje videa."
  ],
  [
    "Stream is stopped: temporary HTTP preview is unavailable.",
    "Tok je zaustavljen: privremeni HTTP pregled nije dostupan."
  ],
  [
    "Temporary HTTP preview is unavailable for this channel.",
    "Privremeni HTTP pregled nije dostupan za ovaj kanal."
  ],
  [
    "HTTP MPEG-TS requires a local mpegts.js and MediaSource support.",
    "HTTP MPEG-TS zahtijeva lokalni mpegts.js i podršku za MediaSource."
  ],
  [
    "Check the channel codecs and availability of new video frames.",
    "Provjerite kodeke kanala i dostupnost novih video kadrova."
  ],
  [
    "Satellite MPEG-2/AC3 may require an H.264/AAC preview for browser playback.",
    "Satelitski MPEG-2/AC3 može zahtijevati H.264/AAC pregled za reprodukciju u pregledniku."
  ],
  [
    "Subscriber name, IP address, Status",
    "Naziv pretplatnika, IP adresa, Status"
  ],
  [
    "HD STREAMS",
    "HD TOKOVI"
  ],
  [
    "HD + SD STREAMS",
    "HD + SD TOKOVI"
  ],
  [
    "SD STREAMS",
    "SD TOKOVI"
  ],
  [
    "WITHOUT HD/SD LABEL",
    "BEZ HD/SD OZNAKE"
  ],
  [
    "Native DVB-S/S2 frontend is available only on Linux.",
    "Native DVB-S/S2 frontend dostupan je samo na Linuxu."
  ],
  [
    "Applies to all selected channels. OnDemand starts the stream and CAM only when an HTTP/HLS client connects; UDP/RTP/SRT/RTSP/RTMP cannot detect a passive receiver.",
    "Vrijedi za sve odabrane kanale. OnDemand pokreće tok i CAM samo kada se poveže HTTP/HLS klijent; UDP/RTP/SRT/RTSP/RTMP ne mogu otkriti pasivnog primatelja."
  ],
  [
    "No input/output CC errors or other errors were detected during the selected period",
    "U odabranom razdoblju nisu otkrivene CC ni druge pogreške"
  ],
  [
    "Estimated quality: frontend does not report CNR/SNR",
    "Procijenjena kvaliteta: frontend ne javlja CNR/SNR"
  ],
  [
    "Selected",
    "Odabrano"
  ],
  [
    "Mode",
    "Način"
  ],
  [
    "Stream is not active",
    "Tok nije aktivan"
  ],
  [
    "Video bitrate",
    "Video bitrate"
  ]
]) uiEnToHr.set(english, croatian);

for (const [english, croatian] of [["203.67: sets latency 1500 ms, rcvlatency/peerlatency 1500 ms, 16 MiB SRT RX/TX buffers, FC 32768 packets and poll-timeout 2000 ms for all SRT inputs and outputs. Use on VPS/VDS with virtual networking; leave disabled on a normal LAN/physical server.","203.67: postavlja SRT latenciju na 1500 ms, RX/TX međuspremnike na 16 MiB, FC na 32768 paketa i timeout na 2000 ms. Koristite na VPS/VDS-u; isključite na običnoj lokalnoj mreži."],["203.75: H.264 and H.265/HEVC support Auto/NVENC/Intel/CPU (x264/x265). When Multibitrate is enabled and an HLS output exists, master.m3u8 is generated with the primary profile plus up to three lower renditions. HEVC is not used for RTMP/YouTube.","203.75: H.264 i H.265/HEVC podržavaju Auto/NVENC/Intel/CPU. Uz višestruki bitrate i HLS izlaz stvara se master.m3u8 s glavnim profilom i do tri niže kvalitete. HEVC se ne koristi za RTMP/YouTube."],["202.79: H.264 supports NVIDIA NVENC, Intel Quick Sync/VA and CPU x264. Auto: NVENC → Intel → x264. Interlaced 576i/1080i is deinterlaced with YADIF over all fields while preserving 50 Hz motion; SPS/PPS are repeated on every IDR.","202.79: H.264 podržava NVIDIA NVENC, Intel Quick Sync/VA i CPU x264. Auto: NVENC → Intel → x264. YADIF uklanja ispreplitanje iz 576i/1080i uz očuvanje 50 Hz gibanja; SPS/PPS se ponavljaju na svakom IDR-u."],["Unavailable:","Nedostupno:"]]) uiEnToHr.set(english, croatian);

uiEnToHr.set('Complete IPTV playlist', 'Cijeli IPTV popis');

for (const [en,hr] of [
  ['XMLTV sources','XMLTV izvori'],
  ['DVB subtitles','DVB titlovi'],
  ['Copy transcoding settings','Kopiraj postavke transkodiranja'],
  ['Paste transcoding settings','Zalijepi postavke transkodiranja'],
  ['Copy video/audio settings to another stream; addresses and PIDs are excluded.','Kopiraj video/audio postavke u drugi tok; adrese i PID-ovi nisu uključeni.'],
  ['Transcoding settings copied to clipboard','Postavke transkodiranja kopirane u međuspremnik'],
  ['Transcoding settings copied for use in another tile','Postavke transkodiranja kopirane za drugu pločicu'],
  ['Transcoding settings pasted. Save to apply.','Postavke transkodiranja zalijepljene. Spremite za primjenu.'],
  ['Clipboard does not contain DVBStreamer5 transcoding settings','Međuspremnik ne sadrži DVBStreamer5 postavke transkodiranja'],
  ['Transcoding is unavailable on this server','Transkodiranje nije dostupno na ovom poslužitelju'],
  ['Some settings are unavailable on this server and were not pasted','Neke postavke nisu dostupne na ovom poslužitelju i nisu zalijepljene'],
  ['Preserve DVB subtitle PID/PMT during transcoding; CMAF unsupported.','Sačuvaj DVB titlove i PMT pri transkodiranju; CMAF nije podržan.'],
  ['Select EPG by channel name','Odaberi EPG prema nazivu kanala'],
  ['Output DVB EIT (WISI)','Izlazni DVB EIT (WISI)'],
  ['Add DVB EIT PID 0x12 to MPEG-TS outputs.','Dodaj DVB EIT PID 0x12 u MPEG-TS izlaze.'],
  ['Enable EPG from DVB EIT or external XMLTV.','Omogući EPG iz DVB EIT-a ili vanjskog XMLTV-a.'],
  ['Search by name or ID; selection assigns the XMLTV channel.','Pretraži po nazivu ili ID-u; odabir pridružuje XMLTV kanal.'],
  ['Refresh XMLTV channel list','Osvježi popis XMLTV kanala'],
  ['Channel name…','Naziv kanala…'],
  ['XMLTV source','XMLTV izvor'],
  ['Add XMLTV source','Dodaj XMLTV izvor'],
  ['XMLTV channel ID','XMLTV ID kanala'],
  ['EPG priority','EPG prioritet'],
  ['Automatic (DVB first)','Automatski (DVB prvi)'],
  ['DVB EIT only','Samo DVB EIT'],
  ['External XMLTV only','Samo vanjski XMLTV'],
  ['Source ID','ID izvora'],
  ['Daily update time','Vrijeme dnevnog ažuriranja'],
  ['Update frequency','Učestalost ažuriranja'],
  ['Daily','Dnevno'],
  ['Weekly','Tjedno'],
  ['Monday','Ponedjeljak'],
  ['Tuesday','Utorak'],
  ['Wednesday','Srijeda'],
  ['Thursday','Četvrtak'],
  ['Friday','Petak'],
  ['Saturday','Subota'],
  ['Sunday','Nedjelja'],
  ['Any source','Bilo koji izvor'],
  ['Load XMLTV channel list','Učitaj popis XMLTV kanala'],
  ['Source follows its configured update schedule.','Izvor slijedi zadani raspored ažuriranja.'],
  ['Enter channel tvg-id or select from downloaded XMLTV.','Unesite tvg-id ili odaberite kanal iz učitanog XMLTV-a.'],
  ['Use XMLTV when satellite EPG is unavailable.','Koristi XMLTV kada satelitski EPG nije dostupan.'],
  ['External XMLTV sources','Vanjski XMLTV izvori'],
  ['Add multiple URLs and daily refresh times. The last good guide is kept on network errors.','Dodajte više URL-ova i vremena osvježavanja. Posljednji uspješni vodič zadržava se pri mrežnim pogreškama.'],
  ['Downloading…','Preuzimanje…'],
  ['No sources configured','Nema konfiguriranih izvora'],
  ['Enabled','Omogućeno'],
  ['Name','Naziv'],
  ['Channels','Kanali'],
  ['programmes','emisija'],
  ['channels','kanala'],
  ['Supports HTTP(S), XML and XML.GZ.','Podržava HTTP(S), XML i XML.GZ.'],
  ['Server local time, HH:MM.','Lokalno vrijeme poslužitelja, HH:MM.'],
  ['Enter an HTTP(S) URL for every source.','Unesite HTTP(S) URL za svaki izvor.'],
  ['Server local time','Lokalno vrijeme poslužitelja'],
  ['Refresh now','Osvježi sada'],
  ['Last successful update: ','Posljednje uspješno ažuriranje: '],
  ['Refresh queued…','Ažuriranje čeka u redu…'],
  ['Error: ','Pogreška: '],
  ['Source not downloaded yet','Izvor još nije preuzet'],
  ['Queued…','Na čekanju…'],
  ['Saving source settings…','Spremanje postavki izvora…'],
  ['XMLTV source removed','XMLTV izvor je uklonjen'],
  ['XMLTV source not found','XMLTV izvor nije pronađen'],
  ['XMLTV is still downloading; check the service logs.','XMLTV se još preuzima; provjerite zapisnik servisa.'],
  ['Status check failed: ','Provjera statusa nije uspjela: '],
  ['Refresh failed to start: ','Pokretanje ažuriranja nije uspjelo: '],
  ['Enter an HTTP(S) URL for every source.','Unesite HTTP(S) URL za svaki izvor.'],
  ['Last successful update','Posljednje uspješno ažuriranje'],
  ['Select or enter XMLTV channel ID','Odaberite ili unesite XMLTV ID kanala'],
  ['Use when satellite EPG is unavailable','Koristi se kada satelitski EPG nije dostupan'],
  ['XMLTV source URL','URL XMLTV izvora'],
  ['Last successful update','Posljednje uspješno ažuriranje'],
  ['No sources configured','Nema konfiguriranih izvora'],
  ['Delete source','Izbriši izvor']
]) uiEnToHr.set(en, hr);

const uiOriginalText = new WeakMap();
const uiOriginalAttrs = new WeakMap();
const uiLocalizedAttributes = ['title', 'placeholder', 'aria-label'];

function translateRuToEn(value) {
  const source = String(value ?? '');
  if (!/[А-Яа-яЁё]/.test(source)) return source;
  const match = source.match(/^(\s*)([\s\S]*?)(\s*)$/);
  const lead = match ? match[1] : '';
  const core = match ? match[2] : source;
  const tail = match ? match[3] : '';
  if (uiRuToEn.has(core)) return lead + uiRuToEn.get(core) + tail;

  let text = core;
  const replacements = [
    [/^([0-9]+)\/([0-9]+) сервисов$/, '$1/$2 services'],
    [/^Выбран файл: (.+)$/, 'Selected file: $1'],
    [/^Удалить файл «(.+)»\?$/, 'Delete file “$1”?'],
    [/^Удалить (.+)$/, 'Delete $1'],
    [/^Файл загружен: (.+)$/, 'File uploaded: $1'],
    [/^Выбран (\/dev\/dvb\/adapter\d+\/frontend\d+)$/, 'Selected $1'],
    [/^Выбран (\/dev\/dvb\/adapter\d+\/frontend\d+) · доступно: (.+)$/, 'Selected $1 · available: $2'],
    [/^Сканирование (\/dev\/dvb\/adapter\d+\/frontend\d+)( · удержание LOCK)?\.\.\.$/, (_m, dev, lock) => `Scanning ${dev}${lock ? ' · keeping LOCK' : ''}...`],
    [/^Удалить MPTS «(.+)»\?$/, 'Delete MPTS “$1”?'],
    [/^Поток ([^\s]+)$/, 'Stream $1'],
    [/^Выход ([0-9]+):(.*)$/, 'Output $1:$2'],
    [/^Ошибка HLS: (.+)$/, 'HLS error: $1'],
    [/^Ошибка HTTP MPEG-TS: (.+)$/, 'HTTP MPEG-TS error: $1'],
    [/^Не удалось получить HTTP-предпросмотр: (.+)$/, 'Failed to get HTTP preview: $1'],
    [/^Поток не активен: (.+)$/, 'Stream is not active: $1'],
    [/^Ошибка media engine: (.+)$/, 'Media engine error: $1'],
    [/^CC-errors MPEG-TS: вход=([0-9]+), выход=([0-9]+)$/, 'MPEG-TS CC errors: input=$1, output=$2'],
    [/^CC-errors MPEG-TS за интервал: вход=([0-9]+), выход=([0-9]+)$/, 'MPEG-TS CC errors for interval: input=$1, output=$2']
  ];
  for (const [pattern, replacement] of replacements) text = text.replace(pattern, replacement);

  // Safe technical phrase replacements for dynamic strings.
  const phrases = [
    [' · свободен', ' · free'], [' · занято ', ' · used '], ['Найдено:', 'Found:'], ['Код.:', 'Encrypted:'], [' не готово', ' not ready'],
    ['ОТКРЫТ A/V', 'CLEAR A/V'], ['ЗАКОДИРОВАН A/V', 'SCRAMBLED A/V'],
    ['A/V пакеты идут, но валидный открытый PES не найден', 'A/V packets are present, but no valid clear PES was found'], [' пак.', ' packets'],
    ['Доступно:', 'Available:'], ['Недоступно:', 'Unavailable:'], [' (недоступен)', ' (unavailable)'],
    ['Кодировщик:', 'Encoder:'], ['Видео:', 'Video:'], ['Аудио:', 'Audio:'],
    ['кбит/с', 'kbps'], [' часов', ' hours'], [' или ', ' or '],
    ['входной bitrate', 'input bitrate'], ['входные CC-errors за интервал', 'input CC errors per interval'],
    ['выходные CC-errors за интервал (общий TS)', 'output CC errors per interval (common TS)'],
    ['нет данных', 'no data'], ['звук включается в плеере', 'audio can be enabled in the player'], ['уровень ', 'level ']
  ];
  for (const [from, to] of phrases) text = text.split(from).join(to);

  if (text.startsWith('Available:') || text.startsWith('Unavailable:')) {
    text = text.replace(/\bда\b/g, 'yes').replace(/\bнет\b/g, 'no');
  }
  return lead + text + tail;
}


function translateEnglishToCroatian(value) {
  const source = String(value ?? '');
  const match = source.match(/^(\s*)([\s\S]*?)(\s*)$/);
  const lead = match ? match[1] : '';
  const core = match ? match[2] : source;
  const tail = match ? match[3] : '';
  if (uiEnToHr.has(core)) return lead + uiEnToHr.get(core) + tail;
  let result = core;
  if (/^(Available|Unavailable):/.test(result)) {
    result = result.replace(/^Available:/, 'Dostupno:')
      .replace(/^Unavailable:/, 'Nedostupno:')
      .replace(/\byes\b/g, 'da').replace(/\bno\b/g, 'ne')
      .replace(/\bnone\b/g, 'nema');
  }
  return lead + result + tail;
}
function translateUiText(value) {
  const source = String(value ?? '');
  if (language === 'ru') return source;
  const english = translateRuToEn(source);
  return language === 'hr' ? translateEnglishToCroatian(english) : language === 'de' ? translateEnglishToGerman(english) : english;
}

function tileRuntimeStatus(value) {
  return String(value ?? '')
    .replace(/\bnative\s+/gi, '')
    .replace(/\s{2,}/g, ' ')
    .trim();
}

function tileRuntimeStatusIsRunning(value) {
  const status = tileRuntimeStatus(value).toLowerCase();
  return /^(?:running|работает)(?:$|\s|\()/.test(status);
}

function localizeUiTextNode(node) {
  if (!node || node.nodeType !== Node.TEXT_NODE || ['SCRIPT','STYLE'].includes(node.parentElement?.tagName) ||
      node.parentElement?.hasAttribute('data-ui-ru')) return;
  const current = node.nodeValue || '';
  if (!uiOriginalText.has(node)) uiOriginalText.set(node, current);
  const source = uiOriginalText.get(node);
  const translated = translateUiText(source);
  if (translated !== current) node.nodeValue = translated;
}

function localizeUiAttributes(element) {
  if (!element || element.nodeType !== Node.ELEMENT_NODE || ['SCRIPT','STYLE'].includes(element.tagName) ||
      element.id === 'languageSelect' || element.id === 'languagePickerLabel' ||
      element.id === 'tileSearchInput' || element.id === 'tileSearchClear' ||
      element.classList?.contains('header-tile-search')) return;
  let originals = uiOriginalAttrs.get(element);
  if (!originals) { originals = new Map(); uiOriginalAttrs.set(element, originals); }
  for (const name of uiLocalizedAttributes) {
    if (!element.hasAttribute(name)) continue;
    // Explicit four-language placeholders must not be reverted by the runtime observer.
    if (name === 'placeholder' && element.hasAttribute('data-placeholder-ru') &&
        element.hasAttribute('data-placeholder-en')) continue;
    const current = element.getAttribute(name) || '';
    if (!originals.has(name)) originals.set(name, current);
    const source = originals.get(name);
    const translated = translateUiText(source);
    if (translated !== current) element.setAttribute(name, translated);
  }
}

function applyRuntimeLocalization(root=document.body) {
  if (!root) return;
  if (root.nodeType === Node.TEXT_NODE) localizeUiTextNode(root);
  if (root.nodeType === Node.ELEMENT_NODE) localizeUiAttributes(root);
  const walker = document.createTreeWalker(root, NodeFilter.SHOW_ELEMENT | NodeFilter.SHOW_TEXT);
  let node;
  while ((node = walker.nextNode())) {
    if (node.nodeType === Node.TEXT_NODE) localizeUiTextNode(node);
    else localizeUiAttributes(node);
  }
}

const uiLocaleObserver = new MutationObserver(mutations => {
  for (const mutation of mutations) {
    if (mutation.type === 'characterData') localizeUiTextNode(mutation.target);
    else if (mutation.type === 'attributes') localizeUiAttributes(mutation.target);
    else for (const node of mutation.addedNodes) applyRuntimeLocalization(node);
  }
});
uiLocaleObserver.observe(document.documentElement, {
  subtree:true, childList:true, characterData:true, attributes:true,
  attributeFilter:uiLocalizedAttributes
});

const nativeUiAlert = window.alert.bind(window);
const nativeUiConfirm = window.confirm.bind(window);
window.alert = message => nativeUiAlert(translateUiText(message));
window.confirm = message => nativeUiConfirm(translateUiText(message));
const donateAddress = 'UQD1uQn5WxhzKLXjL0KOVuJDcRU65pYzgt6pm_gzJM-vT-cN';
const donateQrPath = 'M4 4h7v1H4zM12 4h1v1H12zM14 4h3v1H14zM25 4h3v1H25zM30 4h7v1H30zM4 5h1v1H4zM10 5h1v1H10zM13 5h1v1H13zM15 5h1v1H15zM17 5h2v1H17zM20 5h3v1H20zM26 5h1v1H26zM28 5h1v1H28zM30 5h1v1H30zM36 5h1v1H36zM4 6h1v1H4zM6 6h3v1H6zM10 6h1v1H10zM12 6h3v1H12zM16 6h1v1H16zM18 6h2v1H18zM22 6h1v1H22zM25 6h2v1H25zM28 6h1v1H28zM30 6h1v1H30zM32 6h3v1H32zM36 6h1v1H36zM4 7h1v1H4zM6 7h3v1H6zM10 7h1v1H10zM14 7h1v1H14zM16 7h1v1H16zM18 7h1v1H18zM20 7h1v1H20zM22 7h1v1H22zM24 7h2v1H24zM27 7h2v1H27zM30 7h1v1H30zM32 7h3v1H32zM36 7h1v1H36zM4 8h1v1H4zM6 8h3v1H6zM10 8h1v1H10zM14 8h11v1H14zM26 8h2v1H26zM30 8h1v1H30zM32 8h3v1H32zM36 8h1v1H36zM4 9h1v1H4zM10 9h1v1H10zM12 9h1v1H12zM15 9h1v1H15zM20 9h1v1H20zM22 9h1v1H22zM24 9h1v1H24zM26 9h1v1H26zM30 9h1v1H30zM36 9h1v1H36zM4 10h7v1H4zM12 10h1v1H12zM14 10h1v1H14zM16 10h1v1H16zM18 10h1v1H18zM20 10h1v1H20zM22 10h1v1H22zM24 10h1v1H24zM26 10h1v1H26zM28 10h1v1H28zM30 10h7v1H30zM13 11h1v1H13zM16 11h1v1H16zM22 11h1v1H22zM27 11h2v1H27zM4 12h1v1H4zM6 12h1v1H6zM10 12h2v1H10zM14 12h2v1H14zM17 12h1v1H17zM19 12h1v1H19zM21 12h1v1H21zM23 12h1v1H23zM25 12h1v1H25zM27 12h2v1H27zM31 12h1v1H31zM34 12h1v1H34zM36 12h1v1H36zM4 13h2v1H4zM9 13h1v1H9zM11 13h3v1H11zM16 13h1v1H16zM18 13h2v1H18zM24 13h3v1H24zM28 13h3v1H28zM35 13h2v1H35zM5 14h2v1H5zM10 14h1v1H10zM15 14h1v1H15zM17 14h7v1H17zM25 14h1v1H25zM27 14h2v1H27zM30 14h2v1H30zM34 14h1v1H34zM36 14h1v1H36zM6 15h3v1H6zM11 15h1v1H11zM16 15h1v1H16zM18 15h3v1H18zM22 15h3v1H22zM26 15h2v1H26zM29 15h5v1H29zM35 15h2v1H35zM6 16h1v1H6zM8 16h1v1H8zM10 16h1v1H10zM17 16h6v1H17zM24 16h1v1H24zM30 16h2v1H30zM33 16h2v1H33zM36 16h1v1H36zM4 17h3v1H4zM8 17h2v1H8zM13 17h1v1H13zM15 17h1v1H15zM18 17h1v1H18zM20 17h3v1H20zM24 17h2v1H24zM27 17h5v1H27zM33 17h1v1H33zM35 17h1v1H35zM4 18h2v1H4zM8 18h3v1H8zM12 18h2v1H12zM15 18h2v1H15zM18 18h1v1H18zM20 18h1v1H20zM22 18h1v1H22zM24 18h4v1H24zM30 18h1v1H30zM33 18h2v1H33zM36 18h1v1H36zM5 19h1v1H5zM8 19h2v1H8zM11 19h1v1H11zM13 19h1v1H13zM18 19h3v1H18zM23 19h2v1H23zM28 19h2v1H28zM31 19h2v1H31zM35 19h1v1H35zM6 20h1v1H6zM9 20h2v1H9zM13 20h1v1H13zM15 20h3v1H15zM21 20h1v1H21zM24 20h1v1H24zM30 20h2v1H30zM36 20h1v1H36zM4 21h1v1H4zM7 21h3v1H7zM14 21h1v1H14zM16 21h2v1H16zM19 21h1v1H19zM21 21h1v1H21zM24 21h1v1H24zM27 21h3v1H27zM31 21h1v1H31zM33 21h1v1H33zM36 21h1v1H36zM8 22h1v1H8zM10 22h1v1H10zM13 22h1v1H13zM15 22h1v1H15zM17 22h1v1H17zM19 22h1v1H19zM23 22h1v1H23zM26 22h4v1H26zM32 22h3v1H32zM36 22h1v1H36zM6 23h1v1H6zM8 23h2v1H8zM14 23h2v1H14zM18 23h1v1H18zM20 23h2v1H20zM23 23h1v1H23zM26 23h1v1H26zM30 23h1v1H30zM36 23h1v1H36zM5 24h2v1H5zM8 24h1v1H8zM10 24h2v1H10zM13 24h2v1H13zM16 24h2v1H16zM19 24h1v1H19zM21 24h1v1H21zM25 24h1v1H25zM28 24h1v1H28zM30 24h1v1H30zM32 24h1v1H32zM35 24h1v1H35zM5 25h2v1H5zM8 25h1v1H8zM17 25h2v1H17zM25 25h1v1H25zM27 25h1v1H27zM31 25h1v1H31zM33 25h1v1H33zM35 25h1v1H35zM4 26h2v1H4zM9 26h2v1H9zM12 26h1v1H12zM14 26h1v1H14zM16 26h1v1H16zM18 26h2v1H18zM21 26h1v1H21zM23 26h1v1H23zM26 26h2v1H26zM30 26h1v1H30zM32 26h2v1H32zM36 26h1v1H36zM7 27h1v1H7zM11 27h1v1H11zM13 27h1v1H13zM15 27h2v1H15zM18 27h1v1H18zM28 27h6v1H28zM4 28h4v1H4zM10 28h2v1H10zM13 28h1v1H13zM17 28h3v1H17zM23 28h3v1H23zM28 28h5v1H28zM35 28h2v1H35zM12 29h3v1H12zM18 29h1v1H18zM20 29h1v1H20zM24 29h2v1H24zM28 29h1v1H28zM32 29h1v1H32zM35 29h2v1H35zM4 30h7v1H4zM12 30h1v1H12zM14 30h1v1H14zM16 30h2v1H16zM19 30h6v1H19zM28 30h1v1H28zM30 30h1v1H30zM32 30h1v1H32zM34 30h1v1H34zM36 30h1v1H36zM4 31h1v1H4zM10 31h1v1H10zM16 31h4v1H16zM22 31h1v1H22zM27 31h2v1H27zM32 31h2v1H32zM35 31h1v1H35zM4 32h1v1H4zM6 32h3v1H6zM10 32h1v1H10zM13 32h2v1H13zM16 32h1v1H16zM19 32h14v1H19zM35 32h1v1H35zM4 33h1v1H4zM6 33h3v1H6zM10 33h1v1H10zM15 33h1v1H15zM18 33h1v1H18zM20 33h1v1H20zM22 33h1v1H22zM24 33h2v1H24zM29 33h1v1H29zM31 33h1v1H31zM35 33h2v1H35zM4 34h1v1H4zM6 34h3v1H6zM10 34h1v1H10zM12 34h1v1H12zM15 34h3v1H15zM20 34h1v1H20zM22 34h1v1H22zM24 34h2v1H24zM27 34h1v1H27zM32 34h5v1H32zM4 35h1v1H4zM10 35h1v1H10zM13 35h1v1H13zM16 35h1v1H16zM19 35h2v1H19zM22 35h3v1H22zM30 35h2v1H30zM33 35h1v1H33zM4 36h7v1H4zM12 36h2v1H12zM15 36h1v1H15zM17 36h2v1H17zM21 36h1v1H21zM26 36h1v1H26zM28 36h2v1H28zM32 36h2v1H32zM36 36h1v1H36z';
function t(key, values={}) {
  let value = translations[language]?.[key] ||
    (language === 'hr' ? translateEnglishToCroatian(translations.en[key] || key) : language === 'de' ? translateEnglishToGerman(translations.en[key] || key) : translations.en[key]) || key;
  Object.entries(values).forEach(([name, replacement]) => { value = value.replace(`{${name}}`, replacement); });
  return value;
}
function uiBiText(ru, en) {
  return language === 'ru' ? ru :
    (language === 'hr' ? translateEnglishToCroatian(en) : language === 'de' ? translateEnglishToGerman(en) : en);
}
function uiEscapeAttr(value) {
  return String(value ?? '')
    .replace(/&/g, '&amp;')
    .replace(/"/g, '&quot;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;');
}
function uiBiAttrs(ru, en) {
  return `data-ui-ru="${uiEscapeAttr(ru)}" data-ui-en="${uiEscapeAttr(en)}" data-ui-hr="${uiEscapeAttr(translateEnglishToCroatian(en))}" data-ui-de="${uiEscapeAttr(translateEnglishToGerman(en))}"`;
}
function uiBiPlaceholderAttrs(ru, en) {
  return `data-placeholder-ru="${uiEscapeAttr(ru)}" data-placeholder-en="${uiEscapeAttr(en)}" data-placeholder-hr="${uiEscapeAttr(translateEnglishToCroatian(en))}" data-placeholder-de="${uiEscapeAttr(translateEnglishToGerman(en))}" placeholder="${uiEscapeAttr(uiBiText(ru,en))}"`;
}
function applyExplicitBilingual(root=document) {
  if (!root) return;
  const nodes = [];
  if (root.nodeType === Node.ELEMENT_NODE && root.matches?.('[data-ui-ru][data-ui-en]')) nodes.push(root);
  root.querySelectorAll?.('[data-ui-ru][data-ui-en]').forEach(el => nodes.push(el));
  for (const element of nodes) {
    element.textContent = language === 'ru' ? element.dataset.uiRu :
      (language === 'hr' ? element.dataset.uiHr || translateEnglishToCroatian(element.dataset.uiEn) : language === 'de' ? element.dataset.uiDe || translateEnglishToGerman(element.dataset.uiEn) : element.dataset.uiEn);
  }
  const inputs = [];
  if (root.nodeType === Node.ELEMENT_NODE && root.matches?.('[data-placeholder-ru][data-placeholder-en]')) inputs.push(root);
  root.querySelectorAll?.('[data-placeholder-ru][data-placeholder-en]').forEach(el => inputs.push(el));
  for (const element of inputs) {
    element.placeholder = language === 'ru' ? element.dataset.placeholderRu :
      (language === 'hr' ? element.dataset.placeholderHr || translateEnglishToCroatian(element.dataset.placeholderEn) : language === 'de' ? element.dataset.placeholderDe || translateEnglishToGerman(element.dataset.placeholderEn) : element.dataset.placeholderEn);
  }
}
function applyLanguage() {
  document.documentElement.lang = language;
  document.querySelectorAll('[data-i18n]').forEach(element => { element.textContent = t(element.dataset.i18n); });
  const picker = document.getElementById('languageSelect');
  if (picker) picker.value = language;
  const pickerLabel = document.getElementById('languagePickerLabel');
  if (pickerLabel) pickerLabel.textContent =
    language === 'ru' ? 'Язык' : language === 'hr' ? 'Jezik' :
    language === 'de' ? 'Sprache' : 'Language';
  applyExplicitBilingual(document.body);
  applyRuntimeLocalization(document.body);
  const updateClose=document.getElementById('binaryUpdateClose');
  if(updateClose){
    const closeLabel=language==='ru'?'Закрыть уведомление':language==='hr'?'Zatvori obavijest':language==='de'?'Benachrichtigung schließen':'Close notification';
    updateClose.setAttribute('aria-label',closeLabel);
    updateClose.title=closeLabel;
    updateClose.textContent=''; // The close glyph is CSS-only, never translated.
  }
  const searchInput=document.getElementById('tileSearchInput');
  const searchClear=document.getElementById('tileSearchClear');
  const searchBox=document.querySelector('.header-tile-search');
  const searchLabel=language==='ru'?'Поиск канала, устройства, IP, домена или подсети':
    language==='hr'?'Traži kanal, uređaj, IP, domenu ili podmrežu':
    language==='de'?'Kanal, Gerät, IP, Domain oder Subnetz suchen':
    'Search channel, device, IP, domain or subnet';
  const clearLabel=language==='ru'?'Очистить поиск':
    language==='hr'?'Očisti pretragu':language==='de'?'Suche löschen':'Clear search';
  if(searchInput){searchInput.setAttribute('aria-label',searchLabel);searchInput.placeholder=searchInput.getAttribute('data-placeholder-'+language)||searchLabel;}
  if(searchBox)searchBox.setAttribute('aria-label',searchLabel);
  if(searchClear){searchClear.setAttribute('aria-label',clearLabel);searchClear.title=clearLabel;}
  const searchEmpty=document.getElementById('tileSearchEmpty');
  if(searchEmpty)searchEmpty.textContent=language==='ru'?'Каналы не найдены':
    language==='hr'?'Nema pronađenih kanala':language==='de'?'Keine passenden Kanäle':'No matching channels';
  // Apply the theme label last so new bilingual controls are localized too.
  updateDashboardThemeButton();
}
function selectInterfaceLanguage(nextLanguage) {
  const selected = normalizeLanguage(nextLanguage);
  if (selected === language) return;
  language = selected;
  localStorage.setItem('dvbstreamer5-language', language);
  applyLanguage();
  render(true);
  saveLanguagePreference();
}
function closeSystemMenu() {
  const menu=document.getElementById('systemMenu');
  if (!menu) return;
  menu.removeAttribute('open');
  menu.querySelectorAll('.system-submenu[open]').forEach(section=>section.removeAttribute('open'));
}
// Keep the nested Menu compact: opening one section closes its siblings.
document.querySelectorAll('#systemMenu .system-submenu').forEach(section=>{
  section.addEventListener('toggle',()=>{
    if (!section.open) return;
    document.querySelectorAll('#systemMenu .system-submenu').forEach(other=>{
      if(other!==section)other.open=false;
    });
  });
});
document.addEventListener('click', event => {
  const menu = document.getElementById('systemMenu');
  if (menu && !menu.contains(event.target)) closeSystemMenu();
});
document.addEventListener('click', event => {
  const button = event.target.closest?.('[data-stream-action]');
  if (!button) return;
  const id = button.dataset.streamId || button.closest('.tile[data-stream-id]')?.dataset.streamId || '';
  if (!id) return;
  event.preventDefault();
  event.stopPropagation();
  closeCesboTileMenu();
  try {
    const action = button.dataset.streamAction;
    if (action === 'toggle') {
      const stream = streamById(id);
      toggleStream(id, stream ? (!!stream.active || !!stream.stop_pending) :
        button.dataset.streamActive === '1', button, !!stream?.stop_pending);
    } else if (action === 'edit') {
      editStream(id);
    } else if (action === 'delete') {
      deleteStream(id);
    } else if (action === 'quality') {
      openQualityModal(id);
    } else if (action === 'copy') {
      copyStreamLinks(id, button);
    }
  } catch (error) {
    uiError(error?.message || error);
  }
});
let state = {};
let statePollTimer = null;
let metricsPollTimer = null;
let elapsedDisplayTimer = null;
let uptimeSampleAtMs = 0;
let stateFetchPromise = null;
let metricsFetchPromise = null;
// A poll can arrive while the UDP filter POST is in flight. Hold the requested
// checkbox state across network-table redraws until the server confirms it.
const udpInputFilterPending = new Map();
const systemLoadChartStorageKey = 'dvbstreamer5-system-load-charts-v1';
let systemLoadChartPrefs = {enabled:true, items:{}};
const systemLoadChartHistory = new Map();
let systemLoadChartSampleAt = 0;
let systemLoadChartPeriodSeconds = 360;
let systemLoadDiskHistory = new Map();
let systemLoadChartFetchToken = 0;
let systemLoadServerEpoch = null;
try {
  const savedCharts = JSON.parse(localStorage.getItem(systemLoadChartStorageKey) || 'null');
  if (savedCharts && typeof savedCharts === 'object') {
    systemLoadChartPrefs.enabled = savedCharts.enabled !== false;
    if (savedCharts.items && typeof savedCharts.items === 'object' && !Array.isArray(savedCharts.items))
      systemLoadChartPrefs.items = savedCharts.items;
  }
} catch (_) { /* Browser storage may be disabled. */ }
const dvbCardGroupStorageKey = 'dvbstreamer5-dvb-card-group-open-v1';
const inputSubgroupStorageKey = 'dvbstreamer5-input-subgroup-open-v1';
let inputSubgroupOpen = {};
try {
  const savedSubgroups = JSON.parse(localStorage.getItem(inputSubgroupStorageKey) || '{}');
  if (savedSubgroups && typeof savedSubgroups === 'object' && !Array.isArray(savedSubgroups))
    inputSubgroupOpen = savedSubgroups;
} catch (_) { /* Subgroups remain usable when browser storage is blocked. */ }
let dvbCardGroupOpen = {};
try {
  const savedGroups = JSON.parse(localStorage.getItem(dvbCardGroupStorageKey) || '{}');
  if (savedGroups && typeof savedGroups === 'object' && !Array.isArray(savedGroups))
    dvbCardGroupOpen = savedGroups;
} catch (_) { /* Private browsing or storage restrictions: use collapsed groups. */ }
let lastTileStructureSignature = '';
let lastKnownStreams = [];
let allowEmptyStreamStateOnce = false;
let subscribersModalOpen = false;
let subscriberFormBaseline = '';
let satelliteSignalTimer = null;
let satelliteSignalPending = false;
let satelliteSignalController = null;
let satelliteScanning = false;
let satelliteDiscoverRunning = false;
let satelliteDiscoverCancel = false;
let satelliteTuneGeneration = 0;
let satelliteServices = [];
let satelliteLastScan = null;
let transponderScanPreparing = false;
let activeTransponderEdit = null;
let satelliteModalGeneration = 0;
let dvbAdapters = [];
let dvbCapabilities = {dvbsrcAvailable:false, streamIdSupported:false, diseqcSourceSupported:false};
let camClientsLoaded = false;
let caManagerState = {clients:[]};
let camEditorClients = [];
let camEditorLoaded = false;
let camEditorLoading = false;
let lastCaBackendInventory = null;
let caManagerRefreshFailed = false;
let streamActionBusy = new Set();
let mptsState = {outputs:[]};
let xmltvModalSources = [];
let xmltvSavePending = false;
let xmltvCatalog = [];
let xmltvRefreshPollTimer = null;
let xmltvRefreshPollToken = 0;
function uiError(message) {
  console.error(message);
  const text = translateUiText(String(message || 'UI error'));
  let stack = document.getElementById('uiToastStack');
  if (!stack) {
    stack = document.createElement('div');
    stack.id = 'uiToastStack';
    stack.className = 'ui-toast-stack';
    document.body.appendChild(stack);
  }
  const toast = document.createElement('div');
  toast.className = 'ui-toast';
  const messageEl = document.createElement('span');
  messageEl.textContent = text;
  const close = document.createElement('button');
  close.type = 'button';
  close.className = 'ui-toast-close';
  close.setAttribute('aria-label', t('close'));
  close.title = t('close');
  close.textContent = '×';
  close.addEventListener('click', () => {
    toast.remove();
    if (!stack.children.length) stack.remove();
  });
  toast.appendChild(messageEl);
  toast.appendChild(close);
  stack.appendChild(toast);
  window.setTimeout(() => {
    toast.remove();
    if (!stack.children.length) stack.remove();
  }, 9000);
}
async function fetchJson(url, options={}, timeoutMs=30000) {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), timeoutMs);
  try {
    const response = await fetch(url, {...options, signal: controller.signal});
    let data = {};
    try { data = await response.json(); } catch (_) {}
    if (response.status === 403 &&
        String(url).startsWith('/api/hardware-ci/') &&
        data.error === 'Active administrator panel session required') {
      if (!window.hardwareCiReauthPending) {
        window.hardwareCiReauthPending = true;
        const message = graphicsText(
          'Для управления CI/CAM необходимо повторно войти в панель. Перейти к авторизации?',
          'CI/CAM requires an active administrator session. Sign in again?',
          'Za CI/CAM potrebna je aktivna administratorska sesija. Ponovna prijava?',
          'CI/CAM erfordert eine aktive Administratorsitzung. Erneut anmelden?'
        );
        if (window.confirm(message)) {
          window.location.replace('/logout');
        }
      }
    }
    if (!response.ok) throw new Error(data.error || `HTTP ${response.status}`);
    return data;
  } catch (error) {
    if (error?.name === 'AbortError') throw new Error(`Request timeout: ${url}`);
    throw error;
  } finally {
    clearTimeout(timer);
  }
}
function streamById(id) {
  return (state.streams || []).find(stream => String(stream.id) === String(id));
}
function setStreamStatusMessage(id, message, level='info') {
  const esc = window.CSS?.escape ? CSS.escape(String(id)) : String(id).replace(/["\\]/g, '\\$&');
  const tile = document.querySelector(`.tile[data-stream-id="${esc}"]`);
  const target = tile?.querySelector('[data-role="runtime-status"]');
  if (!target) return;
  target.textContent = translateUiText(message || '');
  target.title = translateUiText(message || '');
  target.dataset.level = level;
}
function markStreamStoppedInUi(id, message='stopped') {
  const stream = streamById(id);
  if (!stream) return;
  stream.active = false;
  stream.stop_pending = false;
  stream.running_seconds = 0;
  stream.running_started_mono_ms = 0;
  stream.status = message;
  stream.using_backup = false;
  stream.bitrate_in_kbps = 0;
  stream.bitrate_out_kbps = 0;
  if (stream.conditional_access_client || stream.ci_plus_input) stream.ca_decode_state = 'offline';
  render(false);
}
function restoreStreamButton(button, text) {
  if (!button) return;
  const current = streamById(button.dataset.streamId);
  if (current?.stop_pending) {
    button.disabled = true;
    button.textContent = streamStoppingLabel();
    return;
  }
  button.disabled = false;
  if (text) button.textContent = text;
}
function saveLanguagePreference() {
  fetch('/api/save-config', {
    method:'POST',
    headers:{'Content-Type':'application/json'},
    body:JSON.stringify({language})
  }).catch(()=>{});
}
function formatElapsedSeconds(value) {
  const seconds = Math.max(0, Math.floor(Number(value) || 0));
  const days = Math.floor(seconds / 86400);
  const hours = Math.floor((seconds % 86400) / 3600);
  const minutes = Math.floor((seconds % 3600) / 60);
  const pad = number => String(number).padStart(2, '0');
  const clock = pad(hours) + ':' + pad(minutes) + ':' + pad(seconds % 60);
  return days ? days + (language === 'ru' ? 'д ' : 'd ') + clock : clock;
}
function updateElapsedDisplays() {
  const now = Date.now();
  const uptime = document.getElementById('programUptime');
  if (uptime && uptimeSampleAtMs && Number.isFinite(Number(state.process_uptime_seconds))) {
    uptime.textContent = formatElapsedSeconds(
      Number(state.process_uptime_seconds) + Math.max(0, (now - uptimeSampleAtMs) / 1000));
  }
  document.querySelectorAll('.elapsed-clock[data-elapsed-base]').forEach(node => {
    const base = Number(node.dataset.elapsedBase);
    const sample = Number(node.dataset.elapsedSyncedAt);
    if (Number.isFinite(base) && Number.isFinite(sample)) {
      node.textContent = formatElapsedSeconds(base + Math.max(0, (now - sample) / 1000));
    }
  });
}
function fetchState() {
  if (stateFetchPromise) return stateFetchPromise;
  stateFetchPromise = fetch('/api/state', {cache:'no-store'})
    .then(response => {
      if (response.status === 403) { window.location.replace('/logout'); throw new Error('Panel session logged out'); }
      if (!response.ok) throw new Error(`state HTTP ${response.status}`);
      return response.json();
    })
    .then(data => {
      if (!Array.isArray(data.streams)) {
        throw new Error('state response does not contain a streams array');
      }
      if (data.streams.length > 0) {
        lastKnownStreams = data.streams;
      } else if (lastKnownStreams.length > 0 && !allowEmptyStreamStateOnce) {
        console.warn('DVBStreamer5 ignored an unexpected empty stream list');
        data.streams = lastKnownStreams;
        data.stream_count = lastKnownStreams.length;
        data.active_count = 0;
      }
      allowEmptyStreamStateOnce = false;
      const storedLanguage = localStorage.getItem('dvbstreamer5-language');
      const serverLanguage = normalizeLanguage(data.language);
      language = normalizeLanguage(storedLanguage || data.language || language);
      localStorage.setItem('dvbstreamer5-language', language);
      data.language = language;
      const cachedInterfaces = Array.isArray(state.interfaces) ? state.interfaces : [];
      const cachedInputInterfaces = Array.isArray(state.input_interfaces) ? state.input_interfaces : [];
      if (!Array.isArray(data.interfaces) || !data.interfaces.length) data.interfaces = cachedInterfaces;
      if (!Array.isArray(data.input_interfaces) || !data.input_interfaces.length) {
        data.input_interfaces = cachedInputInterfaces.length ? cachedInputInterfaces : data.interfaces;
      }
      state = data;
      uptimeSampleAtMs = Date.now();
      applyLanguage();
      try {
        render(false);
        refreshSubscriberSessions();
        updateElapsedDisplays();
      } catch (error) {
        console.error('DVBStreamer5 render failed:', error);
      }
      if (serverLanguage !== language) saveLanguagePreference(data);
      return data;
    })
    .catch(error => {
      console.warn('DVBStreamer5 state refresh failed:', error);
      return null;
    })
    .finally(() => { stateFetchPromise = null; });
  return stateFetchPromise;
}
async function statePollLoop() {
  // V10.8.116: a background browser tab must not keep forcing large /api/state
  // JSON snapshots. Quality history is sampled server-side independently.
  if (!document.hidden) await fetchState();
  clearTimeout(statePollTimer);
  statePollTimer = setTimeout(statePollLoop, document.hidden ? 15000 : 2000);
}
// Bounded, in-browser history: no new backend workers or API requests.
// 120 samples x 3 seconds = approximately 6 minutes per visible series.
const kSystemChartMaxSamples = 120;
const kSystemChartWindowMs = 6 * 60 * 1000;
async function fetchSystemLoadChartHistory() {
  if (!systemLoadChartPrefs.enabled) return;
  const token = ++systemLoadChartFetchToken;
  const period = systemLoadChartPeriodSeconds;
  try {
    const data = await fetchJson('/api/system-load-history?period=' + period, {}, 12000);
    if (token !== systemLoadChartFetchToken || period !== systemLoadChartPeriodSeconds)
      return;
    const history = new Map();
    const rows = Array.isArray(data.samples) ? data.samples : [];
    const cutoff = Date.now() - period * 1000;
    const add = (key, time, value) => {
      if (typeof value !== 'number' || !Number.isFinite(value) ||
          time < cutoff || time > Date.now() + 10000) return;
      let points = history.get(key);
      if (!points) { points = []; history.set(key, points); }
      if (points.length < 3000)
        points.push({t:time, y:Math.max(0,Math.min(100,value))});
    };
    for (const row of rows.slice(-3000)) {
      if (!row || typeof row !== 'object') continue;
      const time = Number(row.t) * 1000;
      if (!Number.isFinite(time)) continue;
      add('cpu',time,row.cpu);
      add('ram',time,row.ram);
      add('app:cpu',time,row.app_cpu);
      add('app:ram',time,row.app_ram);
      if (Array.isArray(row.cores)) {
        for (const core of row.cores.slice(0,256)) {
          if (Array.isArray(core) && core.length===2 &&
              Number.isInteger(core[0]) && core[0]>=0 && core[0]<=4095)
            add('cpu-core:'+core[0],time,core[1]);
        }
      }
      if (Array.isArray(row.gpus)) for (const gpu of row.gpus.slice(0,64)) {
        if (!gpu || typeof gpu.id !== 'string' || gpu.id.length > 160) continue;
        add(gpu.id,time,gpu.usage);
        add('vram:'+gpu.id,time,gpu.vram);
        add('app-vram:'+gpu.id,time,gpu.app_vram);
        if(gpu.engines && typeof gpu.engines==='object') {
          for(const [engine,pct] of Object.entries(gpu.engines).slice(0,32))
            add(gpu.id+':engine:'+engine,time,pct);
        }
        const appGpus=Array.isArray(row.app_gpus)?row.app_gpus:[];
        const matching=appGpus.find(item=>item?.pci_bus_id === gpu.pci_bus_id);
        if (matching?.engines && typeof matching.engines==='object') {
          const appEngines=Object.entries(matching.engines).filter(
            ([,p])=>typeof p==='number' && Number.isFinite(p));
          if(appEngines.length)
            add('app:'+gpu.id,time,Math.max(...appEngines.map(([,p])=>p)));
          for(const [engine,pct] of appEngines.slice(0,32))
            add('app:'+gpu.id+':engine:'+engine,time,pct);
        }
      }
    }
    systemLoadDiskHistory = history;
    refreshSystemLoadPanel(state.system_metrics || {});
  } catch(error) {
    if (token === systemLoadChartFetchToken)
      console.warn('System load disk history unavailable:',error);
  }
}
// Severity colors are semantics, not distinct GPUs or fixed CPU-core colors.
function loadBusyColor(value) {
  if (typeof value !== 'number' || !Number.isFinite(value)) return '#78869a';
  if (value >= 90) return '#f2646a';
  if (value >= 70) return '#ffa24c';
  if (value >= 40) return '#f6ce55';
  return '#46ca88';
}
function loadPercentOrNull(value) {
  return typeof value === 'number' && Number.isFinite(value)
    ? Math.max(0,Math.min(100,value)) : null;
}
function appendLoadLegend(container) {
  const legend = document.createElement('div');
  legend.className = 'load-legend';
  for (const [color,text] of [
    ['#46ca88','0–39%'],['#f6ce55','40–69%'],
    ['#ffa24c','70–89%'],['#f2646a','90–100%']]) {
    const entry = document.createElement('span');
    const marker = document.createElement('i');
    marker.style.background = color;
    entry.append(marker,document.createTextNode(text));
    legend.appendChild(entry);
  }
  container.appendChild(legend);
}
function appendLoadChips(container, heading, entries) {
  const label=document.createElement('div');
  label.className='load-breakdown-heading';
  label.textContent=heading;
  container.appendChild(label);
  const group=document.createElement('div');
  group.className='load-breakdown';
  for (const entry of entries.slice(0,256)) {
    const chip=document.createElement('div');
    chip.className='load-chip';
    const title=document.createElement('div');
    title.className='load-chip-name';
    title.textContent=entry.name;
    const number=document.createElement('div');
    number.className='load-chip-value';
    const percent=loadPercentOrNull(entry.percent);
    number.textContent=percent===null?t('unavailable'):percent.toFixed(1)+'%';
    number.style.color=loadBusyColor(percent);
    const bar=document.createElement('div');
    bar.className='load-chip-meter';
    if(percent!==null){
      const fill=document.createElement('span');
      fill.style.width=percent+'%';
      fill.style.background=loadBusyColor(percent);
      bar.appendChild(fill);
    }
    chip.append(title,number,bar);
    if(entry.details) chip.title=String(entry.details);
    group.appendChild(chip);
  }
  container.appendChild(group);
}
function loadProcessGpuForCard(metrics, gpu) {
  const all=Array.isArray(metrics.process_gpus)?metrics.process_gpus:[];
  const id=String(gpu.pci_bus_id||'').toLowerCase();
  // Exact PCI-BDF match: do not attribute an unrelated Intel/NVIDIA device to
  // the first card when the driver does not expose a DRM process identifier.
  return id ? all.find(x=>String(x.pci_bus_id||'').toLowerCase()===id) || null : null;
}
// V10.8.241: Intel i915/xe generally lacks a card-wide gpu_busy_percent.
// The process GPU engine delta still measures real Video/Render work done by
// DVBStreamer5. Make its scope explicit; NEVER label it host-wide GPU load.
function gpuDisplayLoad(metrics, gpu) {
  const host=Number(gpu?.utilization_percent);
  if (typeof gpu?.utilization_percent==='number' && Number.isFinite(host))
    return {percent:Math.max(0,Math.min(100,host)),scope:'host',engine:''};
  const app=loadProcessGpuForCard(metrics,gpu);
  const engines=loadEngineValues(app?.engines);
  if (!engines.length) return {percent:null,scope:'unavailable',engine:''};
  const peak=engines.reduce((a,b)=>b.percent>a.percent?b:a);
  return {percent:Math.max(0,Math.min(100,peak.percent)),
          scope:'app',engine:peak.name};
}
function loadEngineValues(engines) {
  if(!engines || typeof engines!=='object' || Array.isArray(engines)) return [];
  return Object.entries(engines).filter(([key,value])=>
    typeof value === 'number' && Number.isFinite(value)).slice(0,32)
    .map(([name,percent])=>({name,percent}));
}
// Stable chart colors identify the physical/logical unit, while heat-map
// chips keep their green-yellow-orange-red load severity colors.
function loadSeriesColor(index) {
  const colors = [
    '#57d4c0','#f5cc61','#f58d8d','#b49af8',
    '#75acf6','#e3a96b','#e585ce','#94d583',
    '#e09b58','#78d7ee','#f0a5be','#b0c27b',
    '#baa2ed','#dcdb69','#89c6d7','#e68db0'
  ];
  return colors[index % colors.length];
}
function appendLoadSeriesLegend(container, overlays) {
  if (!overlays?.length) return;
  const group=document.createElement('div');
  group.className='load-series-legend';
  for (const series of overlays.slice(0,48)) {
    const label=document.createElement('label');
    const checkbox=document.createElement('input');
    checkbox.type='checkbox';
    checkbox.checked=systemLoadChartPrefs.items[series.key]!==false;
    checkbox.addEventListener('change',()=>{
      systemLoadChartPrefs.items[series.key]=checkbox.checked;
      saveSystemLoadChartPrefs();
      refreshSystemLoadPanel(state.system_metrics || {});
    });
    const dot=document.createElement('span');
    dot.className='load-series-dot';
    dot.style.background=series.color;
    const name=document.createElement('span');
    name.textContent=series.name;
    label.append(checkbox,dot,name);
    group.appendChild(label);
  }
  container.appendChild(group);
}
function systemLoadGpuChartKey(gpu, index) {
  const source = String(gpu.source || 'DRM');
  const id = gpu.card ? String(gpu.card) : String(index) + ':' + String(gpu.name || gpu.vendor || 'GPU');
  return 'gpu:' + source + ':' + id;
}
function systemLoadChartVisible(key) {
  return systemLoadChartPrefs.enabled !== false &&
    systemLoadChartPrefs.items[key] !== false;
}
function saveSystemLoadChartPrefs() {
  try { localStorage.setItem(systemLoadChartStorageKey, JSON.stringify(systemLoadChartPrefs)); }
  catch (_) { /* Preferences only: not required for streaming. */ }
}
function setSystemLoadChartVisibility(key, enabled) {
  if (key === 'all') {
    systemLoadChartPrefs.enabled = enabled;
    if (!enabled) systemLoadChartHistory.clear();
  } else {
    systemLoadChartPrefs.items[key] = enabled;
    if (!enabled) {
      systemLoadChartHistory.delete(key);
      systemLoadChartHistory.delete('vram:' + key);
    }
  }
  saveSystemLoadChartPrefs();
  if (systemLoadChartPrefs.enabled) void fetchSystemLoadChartHistory();
  else {
    ++systemLoadChartFetchToken;
    systemLoadDiskHistory.clear();
  }
  refreshSystemLoadPanel(state.system_metrics || {});
}
function recordSystemLoadChartSamples(metrics) {
  if (!systemLoadChartPrefs.enabled || document.hidden) return;
  const now = Date.now();
  if (now - systemLoadChartSampleAt < 2000) return;
  systemLoadChartSampleAt = now;
  function record(key, value) {
    if (!systemLoadChartVisible(key) || typeof value !== 'number' || !Number.isFinite(value))
      return;
    let points = systemLoadChartHistory.get(key);
    if (!points) { points = []; systemLoadChartHistory.set(key, points); }
    points.push({t:now, y:Math.max(0,Math.min(100,value))});
    if (points.length > kSystemChartMaxSamples)
      points.splice(0, points.length - kSystemChartMaxSamples);
  }
  record('cpu', metrics.cpu_percent);
  record('ram', metrics.ram_percent);
  record('app:cpu', metrics.process_cpu_percent);
  record('app:ram', metrics.process_ram_percent);
  if (Array.isArray(metrics.cpu_cores)) for(const core of metrics.cpu_cores.slice(0,256)) {
    if(Number.isInteger(core.id) && core.id>=0 && core.id<=4095)
      record('cpu-core:'+core.id,core.percent);
  }
  const gpus = Array.isArray(metrics.gpus) ? metrics.gpus : [];
  gpus.forEach((gpu,index) => {
    const key = systemLoadGpuChartKey(gpu,index);
    record(key, gpu.utilization_percent);
    for(const engine of loadEngineValues(gpu.engines))
      record(key+':engine:'+engine.name,engine.percent);
    const appGpu=loadProcessGpuForCard(metrics,gpu);
    const appEngines=loadEngineValues(appGpu?.engines);
    if(appEngines.length) {
      record('app:'+key,Math.max(...appEngines.map(e=>e.percent)));
      for(const engine of appEngines)
        record('app:'+key+':engine:'+engine.name,engine.percent);
    }
    const used = gpu.memory_used_mb, total = gpu.memory_total_mb;
    const appMemory=typeof gpu.process_memory_used_mb === 'number'
      ? gpu.process_memory_used_mb : appGpu?.memory_used_mb;
    if(typeof appMemory==='number' && typeof total==='number' && total>0)
      record('app-vram:'+key,100*appMemory/total);
    if (typeof used === 'number' && typeof total === 'number' &&
        Number.isFinite(used) && Number.isFinite(total) && total > 0 &&
        systemLoadChartVisible(key))
      record('vram:' + key, 100 * used / total);
  });
  // Disconnected or renamed cards cannot retain their old history indefinitely.
  for (const [key,points] of systemLoadChartHistory) {
    if (!points.length || now - points[points.length - 1].t > kSystemChartWindowMs)
      systemLoadChartHistory.delete(key);
  }
  // Never retain more than 64 GPU series plus the two host metrics.
  while (systemLoadChartHistory.size > 400)
    systemLoadChartHistory.delete(systemLoadChartHistory.keys().next().value);
}
function buildSystemLoadChart(key, secondaryKey, name, appKey=null, overlays=[]) {
  const svgNs = 'http://www.w3.org/2000/svg';
  const node = (tag, attrs, content) => {
    const el = document.createElementNS(svgNs,tag);
    Object.entries(attrs || {}).forEach(([n,v]) => el.setAttribute(n,String(v)));
    if (content !== undefined) el.textContent = String(content);
    return el;
  };
  const svg = node('svg',{viewBox:'0 0 640 160',preserveAspectRatio:'none',
    class:'system-load-graph',role:'img','aria-label':t('chart') + ': ' + name});
  const x0 = 36, x1 = 626, y0 = 13, y1 = 125;
  [0,25,50,75,100].forEach(v => {
    const y = y1 - v * (y1-y0) / 100;
    svg.appendChild(node('line',{x1:x0,x2:x1,y1:y,y2:y,
      stroke:'rgba(147,177,205,.17)','stroke-width':1}));
    svg.appendChild(node('text',{x:30,y:y+3,'text-anchor':'end',
      fill:'#9caac0','font-size':9},v+'%'));
  });
  const now=Date.now();
  const windowMs=systemLoadChartPeriodSeconds*1000;
  const start=now-windowMs;
  svg.appendChild(node('text',{x:x0,y:150,fill:'#9caac0','font-size':10},
    systemLoadChartPeriodSeconds === 86400 ? '-24 h' :
    systemLoadChartPeriodSeconds === 3600 ? '-1 h' : '-6 min'));
  svg.appendChild(node('text',{x:x1,y:150,'text-anchor':'end',
    fill:'#9caac0','font-size':10},t('chartNow')));
  const plot = (id, color, width=2, dashed=false) => {
    const persisted = systemLoadDiskHistory.get(id) || [];
    const recent = systemLoadChartHistory.get(id) || [];
    // Keep at most ~600 SVG coordinates per line, even for a whole-day range.
    const arr = [...persisted, ...recent].filter(p => p.t >= start && p.t <= now);
    if (!arr.length) return;
    arr.sort((a,b) => a.t-b.t);
    const step = Math.max(1,Math.ceil(arr.length/600));
    const sampled = arr.filter((p,index)=>index%step===0 || index===arr.length-1);
    const points = sampled.map(p => {
      const x = x0+(x1-x0)*Math.max(0,Math.min(1,(p.t-start)/windowMs));
      const y = y1-(y1-y0)*p.y/100;
      return [x,y];
    });
    if (points.length === 1) {
      svg.appendChild(node('circle',{cx:points[0][0],cy:points[0][1],
        r:2.5,fill:color}));
    } else {
      const attr={points:points.map(p=>p.join(',')).join(' '),
        fill:'none',stroke:color,'stroke-width':width,
        'stroke-linejoin':'round','stroke-linecap':'round'};
      if(dashed) attr['stroke-dasharray']='4 3';
      svg.appendChild(node('polyline',attr));
    }
  };
  // Draw per-core and per-engine series first so total host/app remain visible.
  for(const series of overlays.slice(0,48)) {
    if(systemLoadChartPrefs.items[series.key]!==false)
      plot(series.key,series.color,1.6);
  }
  plot(key,'#7dd1ff',2.6);
  if (secondaryKey) plot(secondaryKey,'#9fe6aa',2);
  if (appKey) plot(appKey,'#cb9aff',2.7,true);
  return svg;
}
function updateSystemLoad(metrics) {
  const epoch = Number(metrics.system_load_epoch);
  if (Number.isFinite(epoch) && epoch > 0 && epoch !== systemLoadServerEpoch) {
    if (systemLoadServerEpoch !== null) {
      systemLoadChartHistory.clear();
      systemLoadDiskHistory.clear();
      ++systemLoadChartFetchToken;
      if (systemLoadChartPrefs.enabled &&
          document.getElementById('systemLoadContent')) void fetchSystemLoadChartHistory();
    }
    systemLoadServerEpoch = epoch;
  }
  document.getElementById('cpuLoad').textContent = `${Number(metrics.cpu_percent || 0).toFixed(1)}%`;
  document.getElementById('ramLoad').textContent = `${Number(metrics.ram_percent || 0).toFixed(1)}%`;
  const gpus = Array.isArray(metrics.gpus) ? metrics.gpus : [];
  const gpuRows=gpus.map(g=>({gpu:g,reading:gpuDisplayLoad(metrics,g)}));
  const supported=gpuRows.filter(row=>row.reading.percent!==null);
  const gpuLoad = document.getElementById('gpuLoad');
  if (gpuLoad) {
    const peak=supported.length?supported.reduce((a,b)=>
      b.reading.percent>a.reading.percent?b:a):null;
    const appWord=subtitleUiTriText('прил.','app','aplik.');
    gpuLoad.textContent = !gpus.length ? '—' : peak
      ? peak.reading.percent.toFixed(0)+'%'+
        (peak.reading.scope==='app' ? ' · '+String(peak.gpu.vendor||'GPU')+
          ' ('+appWord+')' : '')+
        (gpus.length>1 ? ' ('+gpus.length+')' : '')
      : t('unavailable');
    gpuLoad.title=gpuRows.map(({gpu,reading})=>
      String(gpu.name||gpu.vendor||'GPU')+': '+
      (reading.percent===null?t('unavailable'):
        reading.percent.toFixed(1)+'% '+
        (reading.scope==='app'
          ? '('+subtitleUiTriText('только DVBStreamer5','DVBStreamer5 only','samo DVBStreamer5')+
            (reading.engine ? ', '+reading.engine : '')+')'
          : '('+subtitleUiTriText('весь GPU','whole GPU','cijeli GPU')+')')))
      .join(' · ');
  }
  recordSystemLoadChartSamples(metrics);
  refreshSystemLoadPanel(metrics);
  const table = document.getElementById('networkTableBody');
  if (!table) return;
  const interfaces = metrics.interfaces || [];
  table.innerHTML = interfaces.length ? interfaces.map(iface => {
    const address = String(iface.address || '');
    const pending = udpInputFilterPending.has(address);
    const checked = pending ? udpInputFilterPending.get(address) : !!iface.udp_input_filter;
    return `
    <tr>
      <td>${iface.name}${iface.address ? ` (${iface.address})` : ''}</td>
      <td>${Number(iface.rx_mbps || 0).toFixed(2)} Mbps</td>
      <td>${Number(iface.tx_mbps || 0).toFixed(2)} Mbps</td>
      <td><label><input type="checkbox" data-address="${address}"
        ${checked ? 'checked' : ''}
        ${pending || !address || iface.name === 'lo' ? 'disabled' : ''}
        onchange="setUdpInputFilter(this)"> ${t('udpInputFilter')}</label></td>
    </tr>
  `; }).join('') : `<tr><td colspan="4" class="network-empty">${t('interfacesNotFound')}</td></tr>`;
}
function refreshSystemLoadPanel(metrics) {
  const root = document.getElementById('systemLoadContent');
  if (!root) return;
  root.replaceChildren();
  const master = document.getElementById('systemLoadChartsEnabled');
  if (master) master.checked = systemLoadChartPrefs.enabled !== false;
  const chartWindow = document.getElementById('systemLoadChartsWindow');
  if (chartWindow) chartWindow.style.display = systemLoadChartPrefs.enabled ? '' : 'none';
  appendLoadLegend(root);
  function line(label, percent, detail, chartKey=null, secondaryKey=null, appChartKey=null,
                breakdown=null) {
    const item = document.createElement('div');
    item.className = 'system-load-item';
    const head = document.createElement('div');
    head.className = 'system-load-item-title';
    const name = document.createElement('span');
    name.textContent = label;
    const value = document.createElement('strong');
    value.className = 'system-load-value';
    const available = typeof percent === 'number' && Number.isFinite(percent);
    value.textContent = available ? Math.max(0, Math.min(100, percent)).toFixed(1) + '%' :
      t('unavailable');
    head.appendChild(name);
    if (chartKey) {
      const control = document.createElement('label');
      control.className = 'system-load-graph-option';
      const checkbox = document.createElement('input');
      checkbox.type = 'checkbox';
      checkbox.checked = systemLoadChartPrefs.items[chartKey] !== false;
      checkbox.disabled = systemLoadChartPrefs.enabled === false;
      checkbox.addEventListener('change', () =>
        setSystemLoadChartVisibility(chartKey, checkbox.checked));
      const caption = document.createElement('span');
      caption.textContent = t('chart');
      control.append(checkbox, caption);
      head.appendChild(control);
    }
    head.appendChild(value);
    item.appendChild(head);
    if (available) {
      const track = document.createElement('div');
      track.className = 'system-load-bar';
      const fill = document.createElement('div');
      fill.className = 'system-load-bar-fill';
      fill.style.width = Math.max(0, Math.min(100, percent)) + '%';
      track.appendChild(fill);
      item.appendChild(track);
    }
    if (detail) {
      const info = document.createElement('div');
      info.className = 'system-load-detail';
      info.textContent = detail;
      item.appendChild(info);
    }
    if (breakdown) {
      if (breakdown.appDescription) {
        const info = document.createElement('div');
        info.className = 'load-app-info';
        info.textContent = breakdown.appDescription;
        item.appendChild(info);
      }
      if (Array.isArray(breakdown.chips) && breakdown.chips.length)
        appendLoadChips(item, breakdown.heading || t('logicalCores'), breakdown.chips);
      if (Array.isArray(breakdown.appChips) && breakdown.appChips.length)
        appendLoadChips(item, t('appUsage'), breakdown.appChips);
    }
    if (chartKey && systemLoadChartVisible(chartKey)) {
      const overlays=Array.isArray(breakdown?.overlays)?breakdown.overlays:[];
      item.appendChild(buildSystemLoadChart(chartKey, secondaryKey, label, appChartKey, overlays));
      appendLoadSeriesLegend(item,overlays);
      const legend = document.createElement('div');
      legend.className = 'system-load-chart-legend';
      legend.textContent = '🔵 ' + t('totalUsage') +
        (secondaryKey ? ' · 🟢 ' + t('gpuMemory') : '') +
        (appChartKey ? ' · 🟣 ' + t('appUsage') +
          (appChartKey.startsWith('app-vram:') ? ' (' + t('gpuMemory') + ')' : '') : '');
      item.appendChild(legend);
    }
    root.appendChild(item);
  }
  const ram = Number(metrics.ram_total_mb);
  const ramUsed = Number(metrics.ram_used_mb);
  const formatMb = value => value >= 1024 ? (value / 1024).toFixed(2) + ' GiB' :
    value.toFixed(0) + ' MiB';
  const appCpu=loadPercentOrNull(metrics.process_cpu_percent);
  const cpuCores=Array.isArray(metrics.cpu_cores)?metrics.cpu_cores:[];
  const coreChips=cpuCores.filter(c=>Number.isInteger(c.id)).slice(0,256)
    .map(c=>({id:c.id,name:t('core')+' '+c.id, percent:c.percent}));
  const coreOverlays=coreChips.slice(0,48).map((core,index)=>({
    key:'cpu-core:'+core.id,
    name:core.name,color:loadSeriesColor(index)
  }));
  line('CPU', Number(metrics.cpu_percent || 0), '', 'cpu', null, 'app:cpu', {
    heading:t('logicalCores'),
    chips:coreChips,overlays:coreOverlays,
    appDescription:t('appUsage')+': '+
      (appCpu===null?t('unavailable'):appCpu.toFixed(2)+'% '+t('cpuHostShare'))
  });
  const appRamMb=typeof metrics.process_rss_mb === 'number'
    ? metrics.process_rss_mb : null;
  const appRam=loadPercentOrNull(metrics.process_ram_percent);
  line('RAM', Number(metrics.ram_percent || 0),
    Number.isFinite(ram) && ram > 0 && Number.isFinite(ramUsed) ?
    t('memoryUsed') + ': ' + formatMb(ramUsed) + ' / ' + formatMb(ram) : '',
    'ram',null,'app:ram', {
      appDescription:t('appUsage')+': '+
        (appRamMb===null?t('unavailable'):formatMb(appRamMb))+
        (appRam===null?'':' ('+appRam.toFixed(2)+'%)')
    });
  const gpus = Array.isArray(metrics.gpus) ? metrics.gpus : [];
  if (!gpus.length) {
    line('GPU', null, t('noGpu'));
  } else {
    for (const [index, gpu] of gpus.entries()) {
      const chartKey = systemLoadGpuChartKey(gpu,index);
      const used = Number(gpu.memory_used_mb);
      const total = Number(gpu.memory_total_mb);
      const memory = Number.isFinite(total) && total > 0 && Number.isFinite(used)
        ? t('memoryUsed') + ': ' + formatMb(used) + ' / ' + formatMb(total)
        : t('memoryUsed') + ': ' + t('unavailable');
      const processGpu=loadProcessGpuForCard(metrics,gpu);
      const engines=loadEngineValues(gpu.engines);
      const appEngines=loadEngineValues(processGpu?.engines);
      const appMemory=typeof gpu.process_memory_used_mb==='number' ?
        gpu.process_memory_used_mb : (typeof processGpu?.memory_used_mb==='number' ?
        processGpu.memory_used_mb : null);
      const appChartKey=appEngines.length ? 'app:'+chartKey :
        (appMemory!==null && total>0 ? 'app-vram:'+chartKey : null);
      const appDescription=t('appUsage')+': '+
        (appEngines.length ? appEngines.map(e=>e.name+' '+e.percent.toFixed(1)+'%').join(' · ') :
        t('unavailable')) + ' · '+t('gpuMemory')+': '+
        (appMemory===null ? t('unavailable') : formatMb(appMemory));
      const engineOverlays=engines.slice(0,24).map((engine,ei)=>({
        key:chartKey+':engine:'+engine.name,
        name:engine.name,color:loadSeriesColor(ei)
      }));
      const displayLoad=gpuDisplayLoad(metrics,gpu);
      line(String(gpu.name || gpu.vendor || 'GPU'),
        displayLoad.percent,
        memory + ' · ' + String(gpu.source || 'DRM') +
          (displayLoad.scope==='app'
            ? ' · '+subtitleUiTriText('нагрузка DVBStreamer5','DVBStreamer5 load','opterećenje DVBStreamer5')
            : ''), chartKey,
        Number.isFinite(total) && total > 0 ? 'vram:' + chartKey : null,
        appChartKey,{
          heading:t('gpuEngines'),chips:engines,appChips:appEngines,
          appDescription,overlays:engineOverlays
        });
    }
  }
}
function openGlobalRestartScheduleModal() {
  const policy=state.restart_schedule || {};
  const enabled=policy.enabled===true;
  const days=Array.isArray(policy.weekdays) ? policy.weekdays : [1,2,3,4,5,6,7];
  const hours=Array.isArray(policy.hours) ? policy.hours : [5];
  const dayNames=[
    [1,'Пн','Mon','Pon'],[2,'Вт','Tue','Uto'],[3,'Ср','Wed','Sri'],
    [4,'Чт','Thu','Čet'],[5,'Пт','Fri','Pet'],[6,'Сб','Sat','Sub'],
    [7,'Вс','Sun','Ned']
  ];
  const dayBoxes=dayNames.map(([n,ru,en,hr])=>
    '<label><input type="checkbox" class="restart-schedule-weekday" value="'+n+
    '" '+(days.includes(n)?'checked':'')+' onchange="updateGlobalRestartScheduleSummaries()"><span>'+
    subtitleUiTriText(ru,en,hr)+'</span></label>').join('');
  const hourBoxes=Array.from({length:24},(_,h)=>
    '<label><input type="checkbox" class="restart-schedule-hour" value="'+h+
    '" '+(hours.includes(h)?'checked':'')+' onchange="updateGlobalRestartScheduleSummaries()"><span>'+
    String(h).padStart(2,'0')+'</span></label>').join('');
  openModal(
    '<h2 '+subtitleUiTriAttrs('Расписание перезапуска всех потоков',
        'Restart schedule for all streams','Raspored ponovnog pokretanja svih tokova')+'>'+
      subtitleUiTriText('Расписание перезапуска всех потоков',
        'Restart schedule for all streams','Raspored ponovnog pokretanja svih tokova')+'</h2>'+
    '<label class="checkbox-inline"><input id="restartScheduleEnabled" type="checkbox" '+(enabled?'checked':'')+'>'+
      '<span '+subtitleUiTriAttrs('Включить расписание','Enable schedule','Omogući raspored')+'>'+
      subtitleUiTriText('Включить расписание','Enable schedule','Omogući raspored')+'</span></label>'+
    '<div class="restart-schedule-grid">'+
      '<details class="restart-schedule-dropdown"><summary>'+
        subtitleUiTriText('Дни недели','Weekdays','Dani u tjednu')+
        '<small id="restartScheduleDaysSummary"></small></summary>'+
        '<div class="restart-schedule-options">'+dayBoxes+'</div></details>'+
      '<details class="restart-schedule-dropdown"><summary>'+
        subtitleUiTriText('Часы','Hours','Sati')+
        '<small id="restartScheduleHoursSummary"></small></summary>'+
        '<div class="restart-schedule-options hours">'+hourBoxes+'</div></details>'+
    '</div>'+
    '<label class="restart-schedule-minute"><span '+subtitleUiTriAttrs('Минута (0–59)',
      'Minute (0–59)','Minuta (0–59)')+'>'+
      subtitleUiTriText('Минута (0–59)','Minute (0–59)','Minuta (0–59)')+'</span>'+
      '<input type="number" id="restartScheduleMinute" min="0" max="59" step="1" value="'+
      Math.max(0,Math.min(59,Number(policy.minute)||0))+'"></label>'+
    '<p class="restart-schedule-note" '+subtitleUiTriAttrs(
      'Время сервера. Перезапускаются только работающие плитки, включая активные OnDemand; остановленные вручную не запускаются. Каждый выбранный час — отдельный запуск.',
      'Server local time. Only running streams restart, including active OnDemand; manually stopped streams stay off. Each selected hour is a separate run.',
      'Lokalno vrijeme poslužitelja. Ponovno se pokreću samo aktivni tokovi, uključujući aktivne OnDemand; ručno zaustavljeni ostaju zaustavljeni.')+'>'+
      subtitleUiTriText(
      'Время сервера. Перезапускаются только работающие плитки, включая активные OnDemand; остановленные вручную не запускаются. Каждый выбранный час — отдельный запуск.',
      'Server local time. Only running streams restart, including active OnDemand; manually stopped streams stay off. Each selected hour is a separate run.',
      'Lokalno vrijeme poslužitelja. Ponovno se pokreću samo aktivni tokovi, uključujući aktivne OnDemand; ručno zaustavljeni ostaju zaustavljeni.')+'</p>'+
    '<div class="modal-actions"><button class="button-secondary" onclick="closeModal()">'+t('cancel')+'</button>'+
      '<button id="restartScheduleSave" class="button-primary" onclick="saveGlobalRestartSchedule()">'+t('save')+'</button></div>'
  );
  updateGlobalRestartScheduleSummaries();
}
function updateGlobalRestartScheduleSummaries() {
  const days=[...document.querySelectorAll('.restart-schedule-weekday:checked')].map(e=>Number(e.value));
  const hours=[...document.querySelectorAll('.restart-schedule-hour:checked')].map(e=>Number(e.value));
  const dayNames=language==='ru'?['Пн','Вт','Ср','Чт','Пт','Сб','Вс']:
    language==='hr'?['Pon','Uto','Sri','Čet','Pet','Sub','Ned']:
      ['Mon','Tue','Wed','Thu','Fri','Sat','Sun'];
  const dayLabel=document.getElementById('restartScheduleDaysSummary');
  const hourLabel=document.getElementById('restartScheduleHoursSummary');
  if(dayLabel)dayLabel.textContent=days.map(d=>dayNames[d-1]).join(', ') || '—';
  if(hourLabel)hourLabel.textContent=hours.map(h=>String(h).padStart(2,'0')).join(', ') || '—';
}
async function saveGlobalRestartSchedule() {
  const enabled=document.getElementById('restartScheduleEnabled')?.checked===true;
  const weekdays=[...document.querySelectorAll('.restart-schedule-weekday:checked')].map(e=>Number(e.value));
  const hours=[...document.querySelectorAll('.restart-schedule-hour:checked')].map(e=>Number(e.value));
  const minuteRaw=String(document.getElementById('restartScheduleMinute')?.value ?? '').trim();
  const minuteValue=Number(minuteRaw);
  if (minuteRaw==='' || !Number.isInteger(minuteValue) || minuteValue<0 || minuteValue>59 ||
      (enabled && (!weekdays.length || !hours.length))) {
    uiError(subtitleUiTriText(
      'Укажите минуту от 0 до 59 и выберите дни и часы.',
      'Choose a minute from 0 to 59, weekdays and hours.',
      'Odaberite minutu 0–59, dane i sate.'));
    return;
  }
  const button=document.getElementById('restartScheduleSave');
  if(button)button.disabled=true;
  try {
    const response=await fetch('/api/save-config',{
      method:'POST',headers:{'Content-Type':'application/json'},
      body:JSON.stringify({restart_schedule:{enabled,weekdays,hours,minute:minuteValue}})
    });
    const result=await response.json();
    if(!response.ok || result.result!=='ok')
      throw new Error(result.error || 'Failed to save restart schedule');
    closeModal();
    await fetchState();
  } catch(error) {
    uiError(String(error.message || error));
    if(button)button.disabled=false;
  }
}
function openSystemLoadModal() {
  openModal('<h2>' + t('systemLoad') + '</h2>' +
    '<div class="system-load-charts-toolbar">' +
      '<label class="system-load-graph-option">' +
        '<input type="checkbox" id="systemLoadChartsEnabled"> ' + t('showCharts') +
      '</label>' +
      '<label class="system-load-graph-option" id="systemLoadChartsWindow">' +
        '<select id="systemLoadChartsPeriod">' +
          '<option value="360">6 min</option>' +
          '<option value="3600">1 h</option>' +
          '<option value="86400">24 h</option>' +
        '</select>' +
      '</label>' +
    '</div>' +
    '<div id="systemLoadContent" class="system-load-list"></div>' +
    '<div class="modal-actions"><button class="button-secondary" ' +
      'onclick="closeModal()">' + t('close') + '</button></div>');
  const master = document.getElementById('systemLoadChartsEnabled');
  if (master) {
    master.checked = systemLoadChartPrefs.enabled !== false;
    master.addEventListener('change', () =>
      setSystemLoadChartVisibility('all', master.checked));
  }
  const period = document.getElementById('systemLoadChartsPeriod');
  if (period) {
    period.value = String(systemLoadChartPeriodSeconds);
    period.addEventListener('change', () => {
      systemLoadChartPeriodSeconds = Number(period.value) || 360;
      void fetchSystemLoadChartHistory();
    });
  }
  refreshSystemLoadPanel(state.system_metrics || {});
  void fetchSystemMetrics();
  if (systemLoadChartPrefs.enabled) void fetchSystemLoadChartHistory();
}
async function logoutPanel() {
  closeSystemMenu();
  try {
    const response = await fetch('/api/panel/logout', {
      method: 'POST', credentials: 'same-origin', cache: 'no-store',
      headers: {'X-Requested-With': 'DVBStreamer5'}
    });
    if (!response.ok) throw new Error('Logout HTTP ' + response.status);
    clearTimeout(statePollTimer);
    clearTimeout(metricsPollTimer);
    window.location.replace('/logout');
  } catch (error) {
    uiError(error?.message || error);
  }
}
async function setUdpInputFilter(control) {
  const address = control.dataset.address || '';
  if (!address || udpInputFilterPending.has(address)) return;
  const desired = control.checked;
  udpInputFilterPending.set(address, desired);
  control.disabled = true;
  try {
    const response = await fetch('/api/network/udp-input-filter', {
      method: 'POST',
      headers: {'Content-Type':'application/json'},
      body: JSON.stringify({address, enabled: desired})
    });
    const result = await response.json();
    if (!response.ok || result.result !== 'ok') {
      throw new Error(result.error || `HTTP ${response.status}`);
    }
    // A metrics poll started before the POST might still be returning the old
    // checkbox value. Wait for it, then request a fresh authoritative sample.
    if (metricsFetchPromise) await metricsFetchPromise;
    const metrics = await fetchSystemMetrics();
    if (!metrics) throw new Error('Network filter saved, but metrics could not be refreshed');
    const selected = (metrics.interfaces || []).find(iface => iface.address === address);
    if (!selected || !!selected.udp_input_filter !== desired) {
      throw new Error('UDP filter state was not confirmed by server metrics');
    }
  } catch (error) {
    uiError(error?.message || error);
  } finally {
    udpInputFilterPending.delete(address);
    // The original checkbox may already have been replaced by a 3s poll.
    // Render from the confirmed server state, not from a detached DOM node.
    if (document.getElementById('networkTableBody')) {
      updateSystemLoad(state.system_metrics || {});
    }
  }
}
function fetchSystemMetrics() {
  if (metricsFetchPromise) return metricsFetchPromise;
  metricsFetchPromise = fetch('/api/system-metrics', {cache:'no-store'})
    .then(response => {
      if (response.status === 403) { window.location.replace('/logout'); throw new Error('Panel session logged out'); }
      if (!response.ok) throw new Error(`metrics HTTP ${response.status}`);
      return response.json();
    })
    .then(metrics => {
      state.system_metrics = metrics;
      updateSystemLoad(metrics);
      return metrics;
    })
    .catch(error => {
      console.warn('DVBStreamer5 metrics refresh failed:', error);
      return null;
    })
    .finally(() => { metricsFetchPromise = null; });
  return metricsFetchPromise;
}
async function metricsPollLoop() {
  // Avoid /proc parsing, JSON construction and allocator churn for hidden tabs.
  if (!document.hidden) await fetchSystemMetrics();
  clearTimeout(metricsPollTimer);
  metricsPollTimer = setTimeout(metricsPollLoop, document.hidden ? 15000 : 3000);
}
function playlistCheckboxes() {
  return [...document.querySelectorAll('.playlist-stream-checkbox')];
}
function updatePlaylistSelectionState() {
  const boxes = playlistCheckboxes();
  const selected = boxes.filter(box => box.checked).length;
  const master = document.getElementById('playlistSelectAll');
  const masterLabel = document.getElementById('playlistSelectAllLabel');
  const counter = document.getElementById('playlistSelectionCount');
  if (master) {
    master.checked = boxes.length > 0 && selected === boxes.length;
    master.indeterminate = selected > 0 && selected < boxes.length;
  }
  if (masterLabel) {
    masterLabel.textContent = selected === boxes.length && boxes.length > 0
      ? t('playlistDeselectAll') : t('playlistSelectAll');
  }
  if (counter) counter.textContent = `${t('playlistSelected')}: ${selected}/${boxes.length}`;
}
function togglePlaylistAll(checked) {
  playlistCheckboxes().forEach(box => { box.checked = !!checked; });
  updatePlaylistSelectionState();
}
function playlistSelectedStreams() {
  const streams = state.streams || [];
  return playlistCheckboxes()
    .filter(box => box.checked)
    .map(box => streams[Number(box.dataset.streamIndex)])
    .filter(Boolean);
}
async function loadXmltvCatalog() {
  try {
    const data = await fetchJson('/api/xmltv/channels', {cache:'no-store'}, 20000);
    xmltvCatalog = Array.isArray(data) ? data : [];
    refreshXmltvChannelOptions();
    populateXmltvSelectedName();
  } catch (error) {
    uiError(error?.message || error);
  }
}
function refreshXmltvChannelOptions() {
  const datalist = document.getElementById('streamXmltvChannels');
  const select = document.getElementById('streamXmltvNameMatches');
  const sourceId = document.getElementById('streamXmltvSourceId')?.value || '';
  const search = (document.getElementById('streamXmltvNameSearch')?.value || '')
    .trim().toLocaleLowerCase();
  const channelId = document.getElementById('streamXmltvChannelId')?.value || '';
  const candidates = xmltvCatalog.filter(ch => !sourceId || ch.source_id === sourceId);
  if (datalist) {
    datalist.innerHTML = candidates.slice(0, 5000).map(ch => {
      const caption = String(ch.name || ch.id) + ' [' + String(ch.source_id || '') + ']';
      return '<option value="' + escapeHtmlValue(ch.id || '') +
        '" label="' + escapeHtmlValue(caption) + '"></option>';
    }).join('');
  }
  if (!select) return;
  const matches = candidates.filter(ch => !search ||
    String(ch.name || '').toLocaleLowerCase().includes(search) ||
    String(ch.id || '').toLocaleLowerCase().includes(search));
  select.innerHTML = matches.slice(0, 150).map(ch => {
    const id = String(ch.id || '');
    const name = String(ch.name || id);
    const caption = name + '  ·  ' + id +
      (!sourceId ? '  [' + ch.source_id + ']' : '');
    return '<option value="' + escapeHtmlValue(id) +
      '" data-source="' + escapeHtmlValue(ch.source_id || '') + '"' +
      (id === channelId ? ' selected' : '') + '>' +
      escapeHtmlValue(caption) + '</option>';
  }).join('');
}
function selectXmltvChannelByName() {
  const select = document.getElementById('streamXmltvNameMatches');
  const chosen = select?.selectedOptions?.[0];
  if (!chosen) return;
  const source = document.getElementById('streamXmltvSourceId');
  if (source && chosen.dataset.source) source.value = chosen.dataset.source;
  const id = document.getElementById('streamXmltvChannelId');
  if (id) id.value = chosen.value;
  const search = document.getElementById('streamXmltvNameSearch');
  if (search) search.value = xmltvCatalog.find(ch =>
    ch.id === chosen.value && ch.source_id === chosen.dataset.source)?.name || chosen.value;
}
function populateXmltvSelectedName() {
  const channelId = document.getElementById('streamXmltvChannelId')?.value;
  const sourceId = document.getElementById('streamXmltvSourceId')?.value;
  const search = document.getElementById('streamXmltvNameSearch');
  if (!search || !channelId) return;
  const found = xmltvCatalog.find(ch =>
    ch.id === channelId && (!sourceId || ch.source_id === sourceId));
  if (found) search.value = found.name || found.id;
}
function xmltvRuntimeText(src) {
  const updated = Number(src.last_success || 0)
    ? new Date(Number(src.last_success) * 1000).toLocaleString(
      language === 'ru' ? 'ru-RU' : language === 'hr' ? 'hr-HR' : language === 'de' ? 'de-DE' : 'en-GB')
    : '—';
  const prefix = uiBiText('Последнее успешное обновление: ', 'Last successful update: ');
  let state = '';
  if (src.downloading) {
    state = uiBiText('Загрузка выполняется…', 'Downloading…');
  } else if (src.queued ||
      Number(src.refresh_requested || 0) > Number(src.refresh_completed || 0)) {
    state = uiBiText('Запрос принят, ожидает загрузки…', 'Refresh queued…');
  } else if (src.last_error) {
    state = uiBiText('Ошибка: ', 'Error: ') + String(src.last_error);
  } else if (Number(src.last_success || 0)) {
    state = String(src.channel_count || 0) + ' ' + uiBiText('каналов', 'channels') +
      ', ' + String(src.event_count || 0) + ' ' + uiBiText('передач', 'programmes');
  } else {
    state = uiBiText('Источник ещё не загружен', 'Source not downloaded yet');
  }
  if (src.last_warning && !src.downloading && !src.queued) state += '. ' + src.last_warning;
  return prefix + updated + '. ' + state;
}
function xmltvSourceRow(src, index) {
  return '<div class="form-row full" data-xmltv-row="' + index +
    '" style="border:1px solid rgba(255,255,255,.12);border-radius:8px;padding:10px;margin:5px 0">' +
    '<div class="row-inline compact-row">' +
      '<label class="checkbox-inline"><input type="checkbox" data-xmltv-field="enabled" ' +
        (src.enabled !== false ? 'checked' : '') + ' />' + uiBiText('Включён','Enabled') + '</label>' +
      '<input data-xmltv-field="name" placeholder="' + uiBiText('Название','Name') +
        '" value="' + escapeHtmlValue(src.name || '') + '" />' +
      '<button class="button-danger" type="button" onclick="removeXmltvSource(' + index +
        ')">' + uiBiText('Удалить источник','Delete source') + '</button>' +
    '</div>' +
    '<div class="edit-field-title">' + uiBiText('URL источника XMLTV','XMLTV source URL') + '</div>' +
    '<small class="field-help">' + uiBiText('Поддерживаются HTTP(S), XML и XML.GZ.','Supports HTTP(S), XML and XML.GZ.') + '</small>' +
    '<input data-xmltv-field="url" type="url" value="' + escapeHtmlValue(src.url || '') +
       '" placeholder="https://example.org/epg.xml.gz" />' +
    '<div class="edit-field-title">' + uiBiText('Периодичность и время','Update frequency') + '</div>' +
    '<small class="field-help">' + uiBiText('Время сервера в формате ЧЧ:ММ.','Server local time, HH:MM.') + '</small>' +
    '<div class="row-inline compact-row">' +
    '<select data-xmltv-field="refresh_period">' +
      '<option value="daily" ' + ((src.refresh_period||'daily')==='daily'?'selected':'') + '>' +
        uiBiText('Ежедневно','Daily') + '</option>' +
      '<option value="weekly" ' + (src.refresh_period==='weekly'?'selected':'') + '>' +
        uiBiText('Еженедельно','Weekly') + '</option></select>' +
    '<select data-xmltv-field="refresh_weekday">' +
      ['Sunday','Monday','Tuesday','Wednesday','Thursday','Friday','Saturday']
        .map((en,i)=>'<option value="' + i + '" ' +
          (Number(src.refresh_weekday ?? 1) === i ? 'selected' : '') + '>' +
          uiBiText(['Воскресенье','Понедельник','Вторник','Среда','Четверг','Пятница','Суббота'][i], en) +
          '</option>').join('') + '</select>' +
    '<input data-xmltv-field="refresh_time" type="time" value="' +
      escapeHtmlValue(src.refresh_time || '03:00') + '" /></div>' +
    '<small class="field-help" data-xmltv-runtime="' + escapeHtmlValue(src.id) +
      '" aria-live="polite">' + escapeHtmlValue(xmltvRuntimeText(src)) + '</small>' +
    '<div class="modal-actions"><button class="button-secondary" type="button" data-xmltv-refresh="' +
      escapeHtmlValue(src.id) + '" onclick="refreshXmltvSource(' + index + ')" ' +
      (src.downloading || src.queued ? 'disabled' : '') + '>' +
      (src.downloading ? uiBiText('Загрузка…','Downloading…') :
        src.queued ? uiBiText('В очереди…','Queued…') :
        uiBiText('Обновить сейчас','Refresh now')) + '</button></div>' +
    '</div>';
}
function syncXmltvModalFields() {
  document.querySelectorAll('[data-xmltv-row]').forEach(row => {
    const index = Number(row.dataset.xmltvRow);
    const source = xmltvModalSources[index];
    if (!source) return;
    for (const key of ['name','url','refresh_time','refresh_period','refresh_weekday']) {
      const field = row.querySelector('[data-xmltv-field="' + key + '"]');
      if (field) source[key] = field.value.trim();
    }
    source.refresh_weekday = Number(source.refresh_weekday ?? 1);
    const enabled = row.querySelector('[data-xmltv-field="enabled"]');
    if (enabled) source.enabled = enabled.checked;
  });
}
function stopXmltvRefreshPolling() {
  ++xmltvRefreshPollToken;
  if (xmltvRefreshPollTimer !== null) clearTimeout(xmltvRefreshPollTimer);
  xmltvRefreshPollTimer = null;
}
function renderXmltvModal() {
  stopXmltvRefreshPolling();
  openModal('<h2>' + uiBiText('Внешние источники XMLTV','External XMLTV sources') + '</h2>' +
    '<small class="field-help">' +
    uiBiText('Добавьте несколько URL и время автоматического обновления. Расписание сохраняется при ошибке сети.',
      'Add multiple URLs and daily refresh times. The last good guide is kept on network errors.') +
    '</small>' +
    '<div style="max-height:60vh;overflow:auto">' +
    (xmltvModalSources.length
      ? xmltvModalSources.map(xmltvSourceRow).join('')
      : '<div class="mpts-empty">' + uiBiText('Источники ещё не добавлены','No sources configured') + '</div>') +
    '</div><div class="modal-actions">' +
    '<button class="button-secondary" type="button" onclick="addXmltvSource()">' +
    uiBiText('+ Добавить XMLTV','Add XMLTV source') + '</button>' +
    '<button class="button-secondary" type="button" onclick="closeModal()">' +
    t('cancel') + '</button>' +
    '<button id="xmltvSaveButton" class="button-primary" type="button" onclick="saveXmltvSources()">' +
    t('save') + '</button></div>');
}
// V567 — independent EIT UDP outputs for WISI Chameleon, both actual and
// Barker "other" tables. Source resolution uses the existing per-tile EPG.
let wisiEpgUdpOutputs = [];
let wisiXmltvSources = [];
const wisiXmltvCatalogBySource = new Map();
const wisiXmltvRequests = new Map();
function wisiText(ru,en,hr,de) {
  return language==='ru'?ru:language==='hr'?hr:language==='de'?(de||en):en;
}
function wisiEpgSync() {
  const cards=[...document.querySelectorAll('[data-wisi-output]')];
  if(!cards.length)return;
  // Output settings are edited in the menu. Existing channel lists must
  // survive menu saves unchanged; channel edits happen in the WISI tile.
  const old=new Map(wisiEpgUdpOutputs.map(o=>[String(o.id),o]));
  wisiEpgUdpOutputs=cards.map(card=>{
    const get=key=>card.querySelector('[data-wisi-field="'+key+'"]');
    const id=get('id')?.value||'';
    return {
      id,name:get('name')?.value.trim()||'',
      enabled:!!get('enabled')?.checked,
      auto_start:old.get(id)?.auto_start ?? !!old.get(id)?.enabled,
      output_host:get('host')?.value.trim()||'',
      output_port:Number(get('port')?.value||0),
      interface_address:get('iface')?.value.trim()||'',
      mode:get('mode')?.value||'actual',
      bitrate_kbps:Number(get('bitrate')?.value||3000),
      services:old.get(id)?.services||[]
    };
  });
}
function wisiEpgRender() {
  const text=wisiText;
  const row=(output,index)=>{
    const ifaceOptions=['<option value="">Auto</option>'].concat(
      (state.interfaces||[]).filter(x=>x.address).map(i=>
        '<option value="'+escapeHtmlValue(i.address)+'" '+
        (i.address===output.interface_address?'selected':'')+'>'+
        escapeHtmlValue((i.name||'')+' '+i.address)+'</option>')).join('');
    return '<details data-wisi-output class="wisi-config-output" open>'+
      '<summary><strong>'+escapeHtmlValue(output.name||output.id)+'</strong> — '+
      escapeHtmlValue(output.output_host||'')+':'+Number(output.output_port||0)+'</summary>'+
      '<input type="hidden" data-wisi-field="id" value="'+escapeHtmlValue(output.id||'')+'"/>'+
      '<div class="form-grid">'+
      '<label class="checkbox-inline"><input type="checkbox" data-wisi-field="enabled" '+(output.enabled?'checked':'')+'>'+
       text('Включить UDP EPG','Enable UDP EPG','Uključi UDP EPG','UDP-EPG aktivieren')+'</label>'+
      '<div class="form-row"><label>'+text('Имя плитки','Tile name','Naziv pločice','Kachelname')+'</label>'+
      '<input data-wisi-field="name" maxlength="128" value="'+escapeHtmlValue(output.name||'')+'"/></div>'+
      '<div class="form-row"><label>'+text('IP назначения','Destination IP','Odredišna IP adresa','Ziel-IP')+'</label>'+
      '<input data-wisi-field="host" value="'+escapeHtmlValue(output.output_host||'')+'"/></div>'+
      '<div class="form-row"><label>'+text('UDP порт','UDP port','UDP port','UDP-Port')+'</label>'+
      '<input type="number" min="1" max="65535" data-wisi-field="port" value="'+Number(output.output_port||5002)+'"/></div>'+
      '<div class="form-row"><label>'+text('Интерфейс','Interface','Sučelje','Schnittstelle')+'</label>'+
      '<select data-wisi-field="iface">'+ifaceOptions+'</select></div>'+
      '<div class="form-row"><label>'+text('Режим таблиц EIT','EIT table mode','Način EIT tablica','EIT-Tabellenmodus')+'</label>'+
      '<select data-wisi-field="mode">'+
      '<option value="actual" '+(output.mode==='actual'?'selected':'')+'>Actual (0x4E/0x50)</option>'+
      '<option value="barker" '+(output.mode==='barker'?'selected':'')+'>Barker / Other (0x4F/0x60)</option></select></div>'+
      '<div class="form-row"><label>'+text('Постоянный битрейт TS, кбит/с',
       'Constant TS bitrate, kbps','Stalna brzina TS-a, kb/s','Konstante TS-Bitrate, kbit/s')+'</label>'+
      '<input type="number" min="512" max="12000" step="1" data-wisi-field="bitrate" value="'+
       Number(output.bitrate_kbps||3000)+'"/></div>'+
      '</div>'+
      '<small class="field-help">'+text(
      'Каналов: ','Channels: ','Kanala: ','Kanäle: ')+Number((output.services||[]).length)+'. '+
      text('Каналы добавляются после сохранения через «Редактировать» в отдельной плитке WISI EPG.',
        'Save first, then add channels using Edit on the separate WISI EPG tile.',
        'Najprije spremite, zatim dodajte kanale preko Uredi na zasebnoj WISI EPG pločici.',
        'Zuerst speichern, dann Kanäle über Bearbeiten in der separaten WISI-EPG-Kachel hinzufügen.')+'</small>'+
      '<button type="button" class="button-danger" onclick="wisiEpgRemove('+index+')">'+
      text('Удалить выход','Delete output','Izbriši izlaz','Ausgabe entfernen')+'</button></details>';
  };
  openModal('<h2>'+text('Плитки WISI EPG UDP','WISI EPG UDP tiles','WISI EPG UDP pločice','WISI EPG UDP-Kacheln')+'</h2>'+
    '<small class="field-help">'+text(
     'Создайте отдельную плитку: включите EPG, укажите имя, IP, порт, интерфейс и режим таблиц. Список каналов редактируется после сохранения в плитке.',
     'Create a separate tile: enable EPG, enter name, IP, port, interface and EIT mode. Add channels from the tile after saving.',
     'Stvorite zasebnu pločicu: uključite EPG, unesite naziv, IP, port, sučelje i EIT način. Kanale dodajte u pločici nakon spremanja.',
     'Separate Kachel erstellen: EPG aktivieren, Name, IP, Port, Schnittstelle und EIT-Modus wählen. Kanäle nach dem Speichern in der Kachel hinzufügen.')+
    '</small><div style="max-height:66vh;overflow:auto">'+
    wisiEpgUdpOutputs.map(row).join('')+'</div>'+
    '<div class="modal-actions">'+
    '<button class="button-secondary" type="button" onclick="wisiEpgAdd()">+ '+
    text('Выход','Output','Izlaz','Ausgabe')+'</button>'+
    '<button class="button-secondary" type="button" onclick="closeModal()">'+t('cancel')+'</button>'+
    '<button class="button-primary" type="button" onclick="wisiEpgSave()">'+t('save')+'</button></div>');
}
async function openWisiEpgUdpModal() {
  try {
    const data=await fetchJson('/api/epg-udp/status',{cache:'no-store'});
    wisiEpgUdpOutputs=Array.isArray(data.outputs)?data.outputs:[];
    wisiEpgRender();
  }catch(e){uiError(e?.message||e);}
}
function wisiEpgAdd() {
  wisiEpgSync();
  if(wisiEpgUdpOutputs.length>=8)return;
  wisiEpgUdpOutputs.push({
    id:'wisi-epg-'+Date.now().toString(36),name:'WISI EPG',enabled:false,auto_start:false,
    output_host:'239.255.40.1',output_port:5002,interface_address:'',
    mode:'actual',bitrate_kbps:3000,services:[]
  });
  wisiEpgRender();
}
function wisiEpgRemove(index) {
  wisiEpgSync();
  const output=wisiEpgUdpOutputs[index];
  if(!output)return;
  if(!window.confirm(wisiText(
    'Удалить WISI EPG-плитку и все её привязки каналов?',
    'Delete this WISI EPG tile and all channel mappings?',
    'Izbrisati WISI EPG pločicu i sva pridruživanja kanala?',
    'WISI-EPG-Kachel und alle Kanalzuordnungen löschen?')))return;
  wisiEpgUdpOutputs.splice(index,1);
  wisiEpgRender();
}
function wisiEpgAddExternal(outputId) {
  wisiEpgEditChannel(outputId,-1);
}
function wisiEpgRemoveExternal(outputId,index) {
  void wisiEpgDeleteChannel(outputId,index);
}
function wisiEpgMatchOptions(sourceId, query, selectedId) {
  const candidates=wisiXmltvCatalogBySource.get(sourceId)||[];
  const needle=String(query||'').trim().toLocaleLowerCase();
  return candidates.filter(ch=>
    !needle || String(ch.name||'').toLocaleLowerCase().includes(needle) ||
    String(ch.id||'').toLocaleLowerCase().includes(needle))
    .slice(0,150).map(ch=>{
      const id=String(ch.id||'');
      return '<option value="'+escapeHtmlValue(id)+'" '+
        (id===selectedId?'selected':'')+'>'+
        escapeHtmlValue((ch.name||id)+'  ·  '+id)+'</option>';
    }).join('');
}
function wisiEpgFilterExternal(searchInput) {
  const row=searchInput?.closest('[data-wisi-external]');
  if(!row)return;
  const source=row.querySelector('[data-wisi-xmltv-source]')?.value||'';
  const id=row.querySelector('[data-wisi-xmltv-channel]')?.value||'';
  const matches=row.querySelector('[data-wisi-xmltv-matches]');
  if(matches)matches.innerHTML=wisiEpgMatchOptions(source,searchInput.value,id);
  // Load a source only when its search is used, limiting browser heap for
  // installations configured with many XMLTV providers.
  if(source && !wisiXmltvCatalogBySource.has(source) &&
     !wisiXmltvRequests.has(source))
    void wisiEpgLoadSource(source);
}
function wisiEpgChooseExternal(select) {
  const row=select?.closest('[data-wisi-external]');
  const chosen=select?.selectedOptions?.[0];
  if(!row||!chosen)return;
  const field=row.querySelector('[data-wisi-xmltv-channel]');
  if(field)field.value=chosen.value;
  const display=row.querySelector('[data-wisi-xmltv-display]');
  if(display)display.value=(wisiXmltvCatalogBySource.get(
    row.querySelector('[data-wisi-xmltv-source]')?.value)||[])
    .find(x=>x.id===chosen.value)?.name||chosen.textContent.split('  ·  ')[0];
  const search=row.querySelector('[data-wisi-xmltv-search]');
  if(search)search.value=chosen.textContent.split('  ·  ')[0];
}
function wisiEpgUpdateMatches(sourceId) {
  document.querySelectorAll('[data-wisi-external]').forEach(row=>{
    if(row.querySelector('[data-wisi-xmltv-source]')?.value!==sourceId)return;
    const search=row.querySelector('[data-wisi-xmltv-search]');
    if(search)wisiEpgFilterExternal(search);
  });
}
async function wisiEpgLoadSource(sourceId, force=false) {
  if(!sourceId)return;
  if(!force && wisiXmltvCatalogBySource.has(sourceId)) {
    wisiEpgUpdateMatches(sourceId);
    return;
  }
  let request=wisiXmltvRequests.get(sourceId);
  if(!request) {
    request=fetchJson('/api/xmltv/channels?source_id='+encodeURIComponent(sourceId),
      {cache:'no-store'},30000);
    wisiXmltvRequests.set(sourceId,request);
  }
  try {
    const data=await request;
    // Keep at most two full channel catalogs in the browser at a time.
    // The server retains only channel metadata and selected EPG events.
    wisiXmltvCatalogBySource.delete(sourceId);
    while(wisiXmltvCatalogBySource.size >= 2)
      wisiXmltvCatalogBySource.delete(wisiXmltvCatalogBySource.keys().next().value);
    wisiXmltvCatalogBySource.set(sourceId,Array.isArray(data)?data:[]);
    const wanted=new Set(wisiEpgUdpOutputs.flatMap(output=>
      (output.services||[]).filter(svc=>svc.xmltv_source_id===sourceId)
        .map(svc=>String(svc.xmltv_channel_id||''))));
    for(const item of (Array.isArray(data)?data:[])) {
      if(item?.id&&item?.name&&wanted.has(String(item.id)))
        wisiXmltvDisplayNames.set(String(sourceId)+'\\0'+String(item.id),String(item.name));
    }
    wisiEpgUpdateMatches(sourceId);
    // V599: dashboard tiles also have data-wisi-output-id. Target ONLY the
    // channel list inside the currently open modal, never the first tile.
    const list=document.getElementById('modalContent')?.querySelector(
      '.wisi-epg-channel-list[data-wisi-output-id]');
    if(list&&wisiEpgChannelEditContext===null)
      wisiEpgShowChannelList(list.getAttribute('data-wisi-output-id'));
  } catch(error) {
    uiError(error?.message||error);
  } finally {
    if(wisiXmltvRequests.get(sourceId)===request)
      wisiXmltvRequests.delete(sourceId);
  }
}
function wisiEpgExternalSourceChanged(select) {
  const row=select?.closest('[data-wisi-external]');
  if(!row)return;
  const id=row.querySelector('[data-wisi-xmltv-channel]');
  if(id)id.value='';
  const display=row.querySelector('[data-wisi-xmltv-display]');
  if(display)display.value='';
  const search=row.querySelector('[data-wisi-xmltv-search]');
  if(search)search.value='';
  wisiEpgUpdateMatches(select.value);
  void wisiEpgLoadSource(select.value);
}
function wisiEpgReloadExternal(button) {
  const sourceId=button.closest('[data-wisi-external]')?.querySelector(
    '[data-wisi-xmltv-source]')?.value;
  if(sourceId)void wisiEpgLoadSource(sourceId,true);
}
// WISI EPG virtual-tile channel editor: all mutations use the existing
// persisted /api/epg-udp/save configuration, never a media StreamConfig.
let wisiEpgChannelEditContext=null;
async function wisiEpgOpenTileEditor(outputId) {
  try {
    const [status,sources]=await Promise.all([
      fetchJson('/api/epg-udp/status',{cache:'no-store'}),
      fetchJson('/api/xmltv/status',{cache:'no-store'})
    ]);
    wisiEpgUdpOutputs=Array.isArray(status.outputs)?status.outputs:[];
    wisiXmltvSources=Array.isArray(sources.sources)?sources.sources:[];
    wisiEpgShowChannelList(outputId);
    for(const sourceId of new Set(wisiEpgUdpOutputs.find(
      output=>output.id===outputId)?.services?.filter(svc=>!svc.stream_id)
      .map(svc=>svc.xmltv_source_id).filter(Boolean)||[])) {
      if(!wisiXmltvCatalogBySource.has(sourceId))
        void wisiEpgLoadSource(sourceId);
    }
  } catch(error) { uiError(error?.message||error); }
}
function wisiEpgShowChannelList(outputId) {
  const output=wisiEpgUdpOutputs.find(x=>x.id===outputId);
  if(!output) { uiError(wisiText('Выход WISI EPG не найден.',
    'WISI EPG output not found.','WISI EPG izlaz nije pronađen.',
    'WISI-EPG-Ausgabe nicht gefunden.'));return; }
  wisiEpgChannelEditContext=null;
  const text=wisiText;
  const safeId=escapeHtmlValue(outputId);
  const name=escapeHtmlValue(output.name||output.id);
  const services=output.services||[];
  const row=(svc,index)=>{
    const external=!svc.stream_id;
    const source=wisiXmltvSources.find(x=>x.id===svc.xmltv_source_id);
    const stream=(state.streams||[]).find(x=>x.id===svc.stream_id);
    const sourceName=external ? (source?.name||svc.xmltv_source_id||'XMLTV') :
      text('Плитка','Tile','Pločica','Kachel');
    const channelName=external
      ? wisiChannelDisplayName(svc.xmltv_source_id,svc.xmltv_channel_id,svc.service_id)
      : (stream?.name||svc.stream_id);
    return '<div class="wisi-epg-channel-row">'+
      '<div class="wisi-epg-channel-main"><strong>'+
      escapeHtmlValue(channelName||'—')+'</strong>'+
      '<small>'+escapeHtmlValue(sourceName)+' · '+
      escapeHtmlValue(external?sourceName:(stream?.name||svc.stream_id))+'</small>'+
      '<small>SID '+Number(svc.service_id)+' · TSID '+
      Number(svc.transport_stream_id)+' · ONID '+Number(svc.original_network_id)+'</small></div>'+
      '<div class="wisi-epg-channel-buttons">'+
      '<button class="button-secondary" type="button" onclick="wisiEpgEditChannel(\''+safeId+'\','+index+')">'+
      text('Редактировать','Edit','Uredi','Bearbeiten')+'</button>'+
      '<button class="button-danger" type="button" onclick="wisiEpgRemoveExternal(\''+safeId+'\','+index+')">'+
      text('Удалить','Delete','Izbriši','Löschen')+'</button></div></div>';
  };
  const enabledSources=wisiXmltvSources.filter(src=>src&&src.enabled&&src.id);
  openModal('<h2>'+text('Каналы WISI EPG','WISI EPG channels',
      'WISI EPG kanali','WISI EPG-Kanäle')+' — '+name+'</h2>'+
    '<small class="field-help">'+text(
      'Выход: ','Output: ','Izlaz: ','Ausgabe: ')+
    escapeHtmlValue(output.output_host)+':'+Number(output.output_port)+' · '+
    escapeHtmlValue(output.mode)+' · PID 18. '+
    text('Добавляйте каналы из настроенных источников XMLTV без создания медиапотока.',
      'Add channels from configured XMLTV sources without creating a media stream.',
      'Dodajte kanale iz konfiguriranih XMLTV izvora bez stvaranja medijskog toka.',
      'Kanäle aus konfigurierten XMLTV-Quellen ohne Medienstream hinzufügen.')+'</small>'+
    '<div class="wisi-epg-channel-list" data-wisi-output-id="'+safeId+'">'+
    (services.length ? services.map(row).join('') :
      '<div class="mpts-empty">'+text('Каналы ещё не добавлены',
      'No channels added','Kanali nisu dodani','Noch keine Kanäle')+'</div>')+
    '</div><div class="modal-actions">'+
    '<button class="button-secondary" type="button" onclick="wisiEpgAddExternal(\''+safeId+'\')" '+
       (enabledSources.length?'':'disabled')+'>'+
    '+ '+text('Добавить канал','Add channel','Dodaj kanal','Kanal hinzufügen')+'</button>'+
    '<button class="button-secondary" type="button" onclick="closeModal()">'+
       t('close')+'</button></div>');
}
function wisiEpgEditChannel(outputId,index) {
  const output=wisiEpgUdpOutputs.find(o=>o.id===outputId);
  if(!output)return;
  const original=index<0 ? null : (output.services||[])[index];
  if(index>=0&&!original)return;
  const external=!original?.stream_id;
  const text=wisiText;
  const sourceId=original?.xmltv_source_id ||
    wisiXmltvSources.find(src=>src&&src.enabled&&src.id)?.id || '';
  wisiEpgChannelEditContext={outputId,index};
  const sourceOptions=wisiXmltvSources.map(src=>
    '<option value="'+escapeHtmlValue(src.id)+'" '+
    (src.id===sourceId?'selected':'')+(src.enabled?'':' disabled')+'>'+
    escapeHtmlValue(src.name||src.id)+'</option>').join('');
  const externalFields=
    '<div data-wisi-external="1" class="wisi-xmltv-fields wisi-epg-edit-fields">'+
    '<label>'+text('Источник XMLTV','XMLTV source','XMLTV izvor','XMLTV-Quelle')+
    '<select data-wisi-xmltv-source onchange="wisiEpgExternalSourceChanged(this)">'+
    sourceOptions+'</select></label>'+
    '<label>'+text('Поиск по названию или ID','Search by name or ID',
      'Pretraga po nazivu ili ID-u','Nach Name oder ID suchen')+
    '<input type="search" data-wisi-xmltv-search oninput="wisiEpgFilterExternal(this)" '+
    'placeholder="'+text('Название канала…','Channel name…','Naziv kanala…','Kanalname…')+'"/></label>'+
    '<label class="wisi-xmltv-matches-label">'+
    text('Каналы источника','Source channels','Kanali izvora','Kanäle der Quelle')+
    '<select data-wisi-xmltv-matches size="5" onchange="wisiEpgChooseExternal(this)">'+
    wisiEpgMatchOptions(sourceId,'',original?.xmltv_channel_id||'')+
    '</select></label>'+
    '<label>'+text('Название канала','Channel name','Naziv kanala','Kanalname')+
    '<input readonly data-wisi-xmltv-display value="'+escapeHtmlValue(
      original?.xmltv_channel_id ? wisiChannelDisplayName(sourceId,
        original.xmltv_channel_id,original.service_id) : '')+'"/></label>'+
    '<input type="hidden" maxlength="256" data-wisi-xmltv-channel value="'+
    escapeHtmlValue(original?.xmltv_channel_id||'')+'"/>'+
    '<button class="button-secondary" type="button" onclick="wisiEpgReloadExternal(this)">'+
      text('Обновить список','Refresh list','Osvježi popis','Liste aktualisieren')+'</button></div>';
  const existingStream=(state.streams||[]).find(x=>x.id===original?.stream_id);
  const tileFields='<div class="field-help">'+
    text('EPG существующей плитки','Existing tile EPG',
      'EPG postojeće pločice','EPG bestehender Kachel')+': '+
    escapeHtmlValue(existingStream?.name||original?.stream_id||'')+'</div>';
  openModal('<h2>'+text(index<0?'Добавить EPG-канал':'Редактировать EPG-канал',
    index<0?'Add EPG channel':'Edit EPG channel',
    index<0?'Dodaj EPG kanal':'Uredi EPG kanal',
    index<0?'EPG-Kanal hinzufügen':'EPG-Kanal bearbeiten')+'</h2>'+
    '<div data-wisi-channel-editor>'+
    (external?externalFields:tileFields)+
    '<div class="wisi-epg-ids">'+
    '<label>SID<input data-wisi-sid type="number" min="1" max="65535" value="'+
      Number(original?.service_id||1)+'"/></label>'+
    '<label>TSID<input data-wisi-tsid type="number" min="1" max="65535" value="'+
      Number(original?.transport_stream_id||1)+'"/></label>'+
    '<label>ONID<input data-wisi-onid type="number" min="1" max="65535" value="'+
      Number(original?.original_network_id||1)+'"/></label></div></div>'+
    '<div class="modal-actions">'+
    '<button class="button-secondary" type="button" onclick="wisiEpgShowChannelList(\''+
      escapeHtmlValue(outputId)+'\')">'+text('Назад к каналам','Back to channels',
      'Natrag na kanale','Zurück zu Kanälen')+'</button>'+
    '<button class="button-primary" type="button" onclick="wisiEpgSaveChannel()">'+
      text('Сохранить канал','Save channel','Spremi kanal','Kanal speichern')+'</button></div>');
  if(external&&sourceId)void wisiEpgLoadSource(sourceId);
}
async function wisiEpgSaveChannel() {
  const editor=document.querySelector('[data-wisi-channel-editor]');
  const context=wisiEpgChannelEditContext;
  if(!editor||!context)return;
  const output=wisiEpgUdpOutputs.find(o=>o.id===context.outputId);
  if(!output)return;
  const original=context.index<0?null:output.services[context.index];
  const num=key=>Number(editor.querySelector('[data-wisi-'+key+']')?.value||0);
  const sid=num('sid'),tsid=num('tsid'),onid=num('onid');
  if([sid,tsid,onid].some(v=>!Number.isInteger(v)||v<1||v>65535)){
    uiError(wisiText('SID/TSID/ONID должны быть от 1 до 65535.',
      'SID/TSID/ONID must be from 1 to 65535.',
      'SID/TSID/ONID moraju biti od 1 do 65535.',
      'SID/TSID/ONID müssen zwischen 1 und 65535 liegen.'));
    return;
  }
  const service={stream_id:original?.stream_id||'',xmltv_source_id:'',
    xmltv_channel_id:'',service_id:sid,transport_stream_id:tsid,
    original_network_id:onid};
  if(!service.stream_id){
    service.xmltv_source_id=editor.querySelector('[data-wisi-xmltv-source]')?.value||'';
    service.xmltv_channel_id=editor.querySelector('[data-wisi-xmltv-channel]')?.value.trim()||'';
    if(!service.xmltv_channel_id||!wisiXmltvSources.some(src=>
       src.id===service.xmltv_source_id&&src.enabled)){
      uiError(wisiText('Выберите включённый XMLTV-источник и канал (или укажите ID).',
        'Select an enabled XMLTV source and channel (or enter its ID).',
        'Odaberite uključeni XMLTV izvor i kanal (ili unesite ID).',
        'Aktivierte XMLTV-Quelle und Kanal wählen (oder ID eingeben).'));
      return;
    }
  }
  const outputs=wisiEpgUdpOutputs.map(o=>({...o,services:[...(o.services||[])]}));
  const target=outputs.find(o=>o.id===context.outputId);
  if(!target)return;
  if(context.index<0){
    if(target.services.length>=64){uiError('Maximum 64 EPG channels');return;}
    target.services.push(service);
  } else target.services[context.index]=service;
  try {
    await wisiEpgCommitOutputs(outputs);
    wisiEpgShowChannelList(context.outputId);
  } catch(e){uiError(e?.message||e);}
}
async function wisiEpgDeleteChannel(outputId,index) {
  const output=wisiEpgUdpOutputs.find(o=>o.id===outputId);
  if(!output||!output.services?.[index])return;
  if(!window.confirm(wisiText('Удалить этот EPG-канал?',
    'Delete this EPG channel?','Izbrisati ovaj EPG kanal?',
    'Diesen EPG-Kanal löschen?')))return;
  const outputs=wisiEpgUdpOutputs.map(o=>({...o,services:[...(o.services||[])]}));
  const target=outputs.find(o=>o.id===outputId);
  target.services.splice(index,1);
  try {
    await wisiEpgCommitOutputs(outputs);
    wisiEpgShowChannelList(outputId);
  } catch(e){uiError(e?.message||e);}
}
function wisiEpgSummary(outputs) {
  return (outputs||[]).map(o=>({
    id:o.id,name:o.name,enabled:!!o.enabled,auto_start:!!o.auto_start,
    output_host:o.output_host,output_port:o.output_port,
    interface_address:o.interface_address,mode:o.mode,
    bitrate_kbps:o.bitrate_kbps,
    channel_count:(o.services||[]).length
  }));
}
async function wisiEpgCommitOutputs(outputs) {
  const result=await fetchJson('/api/epg-udp/save',{
    method:'POST',headers:{'Content-Type':'application/json'},
    body:JSON.stringify({outputs})
  });
  if(result.result!=='ok')throw Error(result.error||'EPG UDP save error');
  wisiEpgUdpOutputs=result.status?.outputs||outputs;
  state.epg_udp_outputs=wisiEpgSummary(wisiEpgUdpOutputs);
  render(true);
  return wisiEpgUdpOutputs;
}
async function wisiEpgSave() {
  wisiEpgSync();
  if(wisiEpgUdpOutputs.some(o=>!o.output_host ||
      o.output_port<1 || o.output_port>65535 || !o.name.trim() ||
      !Number.isInteger(o.bitrate_kbps) || o.bitrate_kbps<512 || o.bitrate_kbps>12000)) {
    uiError(wisiText('Укажите имя, IP, UDP-порт и битрейт 512–12000 кбит/с.',
      'Enter a name, IP, UDP port and bitrate 512–12000 kbps.',
      'Unesite naziv, IP, UDP port i brzinu 512–12000 kb/s.',
      'Name, IP, UDP-Port und Bitrate 512–12000 kbit/s angeben.'));
    return;
  }
  try {
    await wisiEpgCommitOutputs(wisiEpgUdpOutputs);
    closeModal();
  }catch(e){uiError(e?.message||e);}
}
async function openXmltvModal() {
  stopXmltvRefreshPolling();
  try {
    const result = await fetchJson('/api/xmltv/status', {cache:'no-store'});
    xmltvModalSources = Array.isArray(result.sources) ? result.sources : [];
    renderXmltvModal();
  } catch (error) { uiError(error?.message || error); }
}
function addXmltvSource() {
  syncXmltvModalFields();
  const id = 'xmltv-' + Date.now().toString(36) + '-' +
    Math.floor(Math.random() * 10000).toString(36);
  xmltvModalSources.push({id, name:'', url:'', enabled:true, refresh_time:'03:00', refresh_period:'daily', refresh_weekday:1});
  renderXmltvModal();
}
function removeXmltvSource(index) {
  syncXmltvModalFields();
  xmltvModalSources.splice(index, 1);
  renderXmltvModal();
}
function setXmltvRowStatus(sourceId, text) {
  const src = xmltvModalSources.find(item => item.id === sourceId);
  if (!src) return;
  const index = xmltvModalSources.indexOf(src);
  const row = Array.from(document.querySelectorAll('[data-xmltv-row]'))
    .find(el => Number(el.dataset.xmltvRow) === index);
  const label = row?.querySelector('[data-xmltv-runtime]');
  if (label) label.textContent = text;
}
function updateXmltvRuntime(status) {
  if (!status || !Array.isArray(status.sources)) return;
  for (const remote of status.sources) {
    const local = xmltvModalSources.find(x => x.id === remote.id);
    if (!local) continue;
    for (const key of ['last_success','last_attempt','last_error','last_warning',
                       'downloading','queued','channel_count','event_count',
                       'refresh_requested','refresh_completed']) {
      local[key] = remote[key];
    }
    const index = xmltvModalSources.indexOf(local);
    const row = Array.from(document.querySelectorAll('[data-xmltv-row]'))
      .find(el => Number(el.dataset.xmltvRow) === index);
    const label = row?.querySelector('[data-xmltv-runtime]');
    if (label) label.textContent = xmltvRuntimeText(local);
    const button = row?.querySelector('[data-xmltv-refresh]');
    if (button) {
      button.disabled = Boolean(remote.downloading || remote.queued);
      button.textContent = remote.downloading ? uiBiText('Загрузка…','Downloading…') :
        remote.queued ? uiBiText('В очереди…','Queued…') :
        uiBiText('Обновить сейчас','Refresh now');
    }
  }
}
async function persistXmltvSources() {
  const sources = xmltvModalSources.map(src => ({
    id:src.id, name:src.name, url:src.url, enabled:src.enabled,
    refresh_time:src.refresh_time, refresh_period:src.refresh_period,
    refresh_weekday:Number(src.refresh_weekday ?? 1)
  }));
  if (sources.some(src => !/^https?:\/\//i.test(src.url || ''))) {
    throw new Error(uiBiText('Укажите HTTP(S) URL каждого источника.',
      'Enter an HTTP(S) URL for every source.'));
  }
  const result = await fetchJson('/api/xmltv/save', {
    method:'POST', headers:{'Content-Type':'application/json'},
    body:JSON.stringify({sources})
  });
  if (result.result !== 'ok') throw new Error(result.error || 'XMLTV save error');
  state.xmltv_sources = sources;
  updateXmltvRuntime(result.status);
  return result;
}
async function saveXmltvSources() {
  // V332: a successful Save closes the XMLTV dialog. Keep unsaved fields
  // visible on failure and prevent duplicate simultaneous POST requests.
  if (xmltvSavePending) return;
  syncXmltvModalFields();
  const button = document.getElementById('xmltvSaveButton');
  xmltvSavePending = true;
  if (button) {
    button.disabled = true;
    button.textContent = uiBiText('Сохранение…', 'Saving…');
  }
  try {
    await persistXmltvSources();
    // Do not close a different dialog if the user navigated away during POST.
    if (button && button.isConnected) closeModal();
  } catch (error) {
    uiError(error?.message || error);
  } finally {
    xmltvSavePending = false;
    if (button && button.isConnected) {
      button.disabled = false;
      button.textContent = t('save');
    }
  }
}
async function pollXmltvRefresh(sourceId, requestId, token, attempt=0) {
  if (token !== xmltvRefreshPollToken ||
      !document.getElementById('modal')?.classList.contains('active')) return;
  try {
    const data = await fetchJson('/api/xmltv/status', {cache:'no-store'}, 15000);
    if (token !== xmltvRefreshPollToken) return;
    updateXmltvRuntime(data);
    const src = (data.sources || []).find(x => x.id === sourceId);
    if (!src) throw new Error(uiBiText('Источник XMLTV удалён', 'XMLTV source removed'));
    if (Number(src.refresh_completed || 0) >= requestId &&
        !src.downloading && !src.queued) {
      if (src.last_error) uiError(src.last_error);
      return;
    }
    if (attempt >= 180) throw new Error(uiBiText(
      'XMLTV всё ещё загружается; проверьте журнал сервиса.',
      'XMLTV is still downloading; check the service logs.'));
    xmltvRefreshPollTimer = setTimeout(() =>
      pollXmltvRefresh(sourceId, requestId, token, attempt + 1), 2000);
  } catch (error) {
    if (token !== xmltvRefreshPollToken) return;
    setXmltvRowStatus(sourceId, uiBiText('Ошибка проверки: ','Status check failed: ') +
      String(error?.message || error));
    uiError(error?.message || error);
  }
}
async function refreshXmltvSource(index) {
  syncXmltvModalFields();
  const src = xmltvModalSources[index];
  if (!src || !src.id) return;
  const sourceId = src.id;
  const token = ++xmltvRefreshPollToken;
  if (xmltvRefreshPollTimer !== null) clearTimeout(xmltvRefreshPollTimer);
  const row = Array.from(document.querySelectorAll('[data-xmltv-row]'))
    .find(el => Number(el.dataset.xmltvRow) === index);
  const button = row?.querySelector('[data-xmltv-refresh]');
  if (button) button.disabled = true;
  setXmltvRowStatus(sourceId, uiBiText('Сохранение настроек…','Saving source settings…'));
  try {
    // Users can edit a URL and press Refresh directly; save the edited value
    // before scheduling the download to avoid refreshing the old URL.
    await persistXmltvSources();
    const result = await fetchJson('/api/xmltv/refresh', {
      method:'POST',headers:{'Content-Type':'application/json'},
      body:JSON.stringify({id:sourceId})
    });
    if (result.result !== 'ok') throw new Error(result.error || 'XMLTV refresh error');
    const remote = (result.status?.sources || []).find(x => x.id === sourceId);
    if (!remote) throw new Error(uiBiText('Источник XMLTV не найден','XMLTV source not found'));
    const requestId = Number(remote.refresh_requested || 0);
    updateXmltvRuntime(result.status);
    // Acknowledgement is immediate, downloading is asynchronous; keep the
    // dialog open and follow status until this specific request completes.
    if (token === xmltvRefreshPollToken)
      await pollXmltvRefresh(sourceId, requestId, token);
  } catch (error) {
    if (token !== xmltvRefreshPollToken) return;
    if (button) button.disabled = false;
    setXmltvRowStatus(sourceId, uiBiText('Не удалось запустить обновление: ',
      'Refresh failed to start: ') + String(error?.message || error));
    uiError(error?.message || error);
  }
}
function openPlaylistModal() {
  const streams = state.streams || [];
  if (!streams.length) {
    uiError(t('noStreams'));
    return;
  }
  const rows = streams.map((stream, index) => {
    const name = escapeHtmlValue(stream.name || stream.id || `#${index + 1}`);
    const id = escapeHtmlValue(stream.id || '');
    const outputCount = streamLinks(stream).length;
    return `
      <label style="display:flex;align-items:center;gap:10px;padding:9px 10px;border:1px solid rgba(255,255,255,.08);border-radius:9px;background:rgba(255,255,255,.025);cursor:pointer">
        <input type="checkbox" class="playlist-stream-checkbox" data-stream-index="${index}" checked onchange="updatePlaylistSelectionState()" style="width:17px;height:17px;flex:0 0 auto">
        <span style="min-width:0;flex:1"><strong style="display:block;color:#fff;overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${name}</strong><span style="display:block;color:#8f99aa;font-size:.72rem;overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${id}</span></span>
        <span style="color:#9aa3b1;font-size:.72rem;white-space:nowrap">${outputCount} OUT</span>
      </label>`;
  }).join('');
  openModal(`
    <h2>${t('playlist')}</h2>
    <div style="display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap;margin:10px 0 12px">
      <label style="display:inline-flex;align-items:center;gap:8px;cursor:pointer">
        <input id="playlistSelectAll" type="checkbox" checked onchange="togglePlaylistAll(this.checked)" style="width:17px;height:17px">
        <strong id="playlistSelectAllLabel">${t('playlistDeselectAll')}</strong>
      </label>
      <span id="playlistSelectionCount" style="color:#9aa3b1;font-size:.76rem"></span>
    </div>
    <div style="color:#9aa3b1;font-size:.76rem;margin-bottom:8px">${t('playlistChannels')}</div>
    <div style="display:grid;gap:7px;max-height:52vh;overflow:auto;padding-right:4px">${rows}</div>
    <div class="modal-actions" style="margin-top:14px">
      <a class="button-secondary" href="/epg.xml" target="_blank" rel="noopener">${uiBiText('EPG XMLTV','EPG XMLTV')}</a>
      <a class="button-secondary" href="/playlist.m3u" download="dvbstreamer5-all-outputs.m3u">${uiBiText('Полный IPTV-плейлист','Complete IPTV playlist')}</a>
      <button class="button-secondary" onclick="closeModal()">${t('cancel')}</button>
      <button class="button-primary" onclick="downloadSelectedVlcPlaylist()">${t('playlistDownload')}</button>
    </div>`);
  updatePlaylistSelectionState();
}
function downloadVlcPlaylist(streams = state.streams || []) {
  const entries = streams.flatMap(stream => {
    const links = streamLinks(stream);
    return links.map(link => {
      const suffix = links.length > 1 && link.output_type ? ` ${String(link.output_type).toUpperCase()}` : '';
      const name = String((stream.name || stream.id) + suffix).replace(/[\r\n]/g, ' ').trim();
      const attr = value => String(value ?? '').replace(/[\x00-\x1f"]/g, ' ');
      const channelId = attr(stream.tvg_id || stream.id || '');
      const channelName = attr(stream.service_name || stream.name || stream.id);
      const sid = Number(stream.remap_enabled ? stream.service_id : stream.input_service_id);
      const sidAttr = Number.isInteger(sid) && sid > 0 && sid <= 65535 ? ` tvg-sid="${sid}"` : '';
      return `#EXTINF:-1 tvg-id="${channelId}" tvg-name="${channelName}" group-title="DVBStreamer5"${sidAttr},${name}\n${link.url}`;
    });
  });
  if (!entries.length) {
    uiError(t('playlistNoPlayableLinks'));
    return false;
  }
  const xmltv = window.location.origin + '/epg.xml';
  const content = `#EXTM3U url-tvg="${xmltv}" x-tvg-url="${xmltv}"\n${entries.join('\n')}\n`;
  const blob = new Blob([content], {type:'audio/x-mpegurl;charset=utf-8'});
  const url = URL.createObjectURL(blob);
  const link = document.createElement('a');
  link.href = url;
  link.download = 'dvbstreamer5-playlist.m3u';
  document.body.appendChild(link);
  link.click();
  link.remove();
  URL.revokeObjectURL(url);
  return true;
}
function downloadSelectedVlcPlaylist() {
  const streams = playlistSelectedStreams();
  if (!streams.length) {
    uiError(t('playlistNoSelection'));
    return;
  }
  if (downloadVlcPlaylist(streams)) closeModal();
}
function updateHeaderHeight() {
  const header = document.querySelector('header');
  const height = header ? Math.ceil(header.getBoundingClientRect().height) : 58;
  document.documentElement.style.setProperty('--header-height', `${height}px`);
}
window.addEventListener('resize', updateHeaderHeight);
updateHeaderHeight();
function modalCloseButton() {
  return `<button class="modal-close" onclick="closeModal()" aria-label="${t('close')}">×</button>`;
}
function openModal(html) {
  subscribersModalOpen = false;
  document.getElementById('modalContent').innerHTML = modalCloseButton() + html;
  document.getElementById('modalContent').className = 'modal-content';
  // Explicit RU/EN pairs feed all three RU/EN/HR locales for each changed
  // interactive option. This keeps dynamic modal content in sync with the
  // global language switch without relying on heuristic text replacement.
  applyExplicitBilingual(document.getElementById('modalContent'));
  document.getElementById('modal').classList.remove('quality-open', 'stream-open', 'satellite-open');
  document.getElementById('modal').classList.add('active');
}
function closeModal() {
  subscribersModalOpen = false;
  stopXmltvRefreshPolling();
  stopQualityAutoRefresh();
  stopSatelliteSignalPolling();
  activeTransponderEdit=null;
  ++satelliteModalGeneration;
  transponderScanPreparing=false;
  document.getElementById('modal').classList.remove('active', 'quality-open', 'stream-open', 'satellite-open');
}
function escapeHtmlValue(value) {
  return String(value ?? '').replace(/[&<>"']/g, ch => ({
    '&':'&amp;',
    '<':'&lt;',
    '>':'&gt;',
    '"':'&quot;',
    "'":'&#39;'
  })[ch]);
}
function normalizedOutputType(stream) {
  const raw = String(stream.output_type || 'udp').toLowerCase();
  if (raw === 'udp') return stream.cbr ? 'udp-cbr' : 'udp-vbr';
  if (raw === 'udp_cbr' || raw === 'udpcbr') return 'udp-cbr';
  if (raw === 'udp_vbr' || raw === 'udpvbr') return 'udp-vbr';
  return raw;
}
function outputConfigsForStream(stream) {
  const makeOutput = output => ({
    output_type: output.output_type || 'udp-cbr',
    output_mode: output.output_mode || 'listener',
    output_host: output.output_host || '127.0.0.1',
    output_port: Number(output.output_port || 1234),
    interface_address: String(output.interface_address || ''),
    srt_latency_ms: Number(output.srt_latency_ms ?? output.srt_output_latency_ms ?? 120),
    srt_passphrase: String(output.srt_passphrase ?? output.srt_output_passphrase ?? ''),
    srt_streamid: String(output.srt_streamid ?? output.srt_output_streamid ?? ''),
    srt_pbkeylen: Number(output.srt_pbkeylen ?? output.srt_output_pbkeylen ?? 16),
    cbr: stream.cbr
  });
  if (Array.isArray(stream.outputs) && stream.outputs.length) {
    return stream.outputs.map(makeOutput);
  }
  return [
    makeOutput(stream),
    ...(Array.isArray(stream.additional_outputs) ? stream.additional_outputs.map(makeOutput) : [])
  ];
}
// V513: 0.0.0.0 / :: is the explicit automatic *advertised-link* mode.
 // Never substitute manually typed IPv4, IPv6, multicast or DNS addresses.
function outputHostIsAuto(host) {
  const value = String(host ?? '').trim();
  return value === '' || value === '0.0.0.0' || value === '::' || value === '[::]';
}
function advertisedOutputLink(link) {
  if (!link || !link.url) return '';
  const type = String(link.output_type || '').toLowerCase();
  const listener = String(link.output_mode || 'listener').toLowerCase() !== 'caller';
  if (!outputHostIsAuto(link.output_host) ||
      !(type === 'http' || type === 'hls' || (type === 'srt' && listener)))
    return link.url;
  // Use the URL of the current admin browser session, not Host/X-Forwarded-Host
  // from an API request and never a guessed first network interface.
  try {
    const browserHost = window.location.hostname;
    if (!browserHost) return link.url;
    const url = new URL(link.url);
    url.hostname = browserHost;
    return url.toString();
  } catch (_) {
    return link.url;
  }
}
function streamLinks(stream) {
  const raw = Array.isArray(stream.vlc_links) && stream.vlc_links.length
    ? stream.vlc_links.filter(link => link.url)
    : (stream.vlc_link ? [{output_type: normalizedOutputType(stream), output_mode: stream.output_mode, output_host: stream.output_host, url: stream.vlc_link}] : []);
  return raw.map(link => ({...link, url: advertisedOutputLink(link)}));
}
function outputBadgeText(stream) {
  const outputs = outputConfigsForStream(stream);
  return outputs.length > 1 ? `${outputs.length} OUT` : normalizedOutputType(outputs[0] || stream).toUpperCase();
}
// Legacy sub-kbps transport markers are preserved for backward compatibility.
// Preserve this legacy carrier exactly unless the operator changes controls.
function decodeWisiCbrProfile(rawRate) {
  const raw=Math.trunc(Number(rawRate)||2000000);
  const marker=((raw%1000)+1000)%1000;
  const sourcePcr=marker===777||marker===799||(marker>=800&&marker<=829);
  let startupMs=3000;
  if(marker===699||marker===799) startupMs=0;
  else if(marker>=700&&marker<=729) startupMs=(marker-699)*500;
  else if(marker>=800&&marker<=829) startupMs=(marker-799)*500;
  return {bitrateKbps:Math.floor(raw/1000),marker,
          mode:sourcePcr?'source':'fixed',startupMs};
}
function encodeWisiCbrTargetBitrate(kbps, savedRaw, mode, startupMs) {
  const rate=Number(kbps),ms=Number(startupMs);
  if(!Number.isInteger(rate)||rate<100||rate>100000||
     !Number.isSafeInteger(rate*1000)||
     (mode!=='source'&&mode!=='fixed')||
     !Number.isInteger(ms)||ms<0||ms>15000||ms%500!==0)
     throw new Error('Invalid CBR bitrate, PCR mode or startup buffer');
  const old=decodeWisiCbrProfile(savedRaw);
  if(mode===old.mode&&ms===old.startupMs) return rate*1000+old.marker;
  const marker=ms===0?(mode==='source'?799:699)
    :ms===3000?(mode==='source'?777:0)
    :(mode==='source'?799:699)+ms/500;
  return rate*1000+marker;
}
function streamBitrateMode(stream) {
  const type = normalizedOutputType(stream);
  if (type === 'udp-cbr') return 'CBR';
  if (type === 'udp-vbr') return 'VBR';
  return stream.cbr ? 'CBR' : 'VBR';
}
function streamTileStructureSignature(stream) {
  return {
    id: stream.id,
    name: stream.name,
    input_uri: stream.input_uri,
    dvb_input: stream.dvb_input === true,
    dvb_adapter: stream.dvb_adapter,
    dvb_frontend: stream.dvb_frontend,
    dvb_card_key: stream.dvb_card_key || '',
    backup_input_uri: stream.backup_input_uri,
    backup_input_type: stream.backup_input_type,
    backup_file_loop: stream.backup_file_loop,
    input_service_id: stream.input_service_id,
    service_id: stream.service_id,
    epg_enabled: stream.epg_enabled === true,
    conditional_access_client: stream.conditional_access_client,
    hardware_ci_device: stream.hardware_ci_device,
    hardware_ci_limit: stream.hardware_ci_limit,
    hardware_ci_slot: stream.hardware_ci_slot,
    hardware_ci_assignment: stream.hardware_ci_assignment,
    hardware_ci_priority: stream.hardware_ci_priority,
    hardware_ci_wait_seconds: stream.hardware_ci_wait_seconds,
    ci_plus_input: stream.ci_plus_input === true,
    ci_plus_backend: stream.ci_plus_backend || '',
    activation_mode: stream.activation_mode || 'online',
    cbr: stream.cbr,
    outputs: outputConfigsForStream(stream),
    links: streamLinks(stream)
  };
}
function tilesStructureSignature() {
  return JSON.stringify({
    language,
    tileLayoutMode,
    streams: (state.streams || []).map(streamTileStructureSignature),
    // WISI virtual tiles are independent of stream counts and media actions.
    wisi_epg: (state.epg_udp_outputs || []).map(o=>[
      o.id,o.name,o.enabled,o.auto_start,o.output_host,o.output_port,
      o.interface_address,o.mode,o.bitrate_kbps,o.channel_count])
  });
}
function streamDvbCardKey(stream) {
  if (stream?.dvb_input !== true) return null;
  const adapter = Number(stream.dvb_adapter);
  const key = String(stream.dvb_card_key || '').trim();
  if (key && key.length <= 100 && /^(pci|usb|adapter):[a-zA-Z0-9._:-]+$/.test(key))
    return key;
  return 'adapter:' + (Number.isInteger(adapter) && adapter >= 0 ? adapter : 'unknown');
}
function sortDvbCardStreams(a,b) {
  const aa=Number(a.dvb_adapter), ba=Number(b.dvb_adapter);
  if (Number.isFinite(aa) && Number.isFinite(ba) && aa!==ba) return aa-ba;
  const af=Number(a.dvb_frontend),bf=Number(b.dvb_frontend);
  if (Number.isFinite(af) && Number.isFinite(bf) && af!==bf) return af-bf;
  return String(a.name||a.id).localeCompare(String(b.name||b.id),language,{numeric:true,sensitivity:'base'});
}
function makeDvbCardGroups(streams) {
  const groups=new Map(),network=[];
  for(const stream of streams) {
    const key=streamDvbCardKey(stream);
    if(!key){network.push(stream);continue;}
    if(!groups.has(key))groups.set(key,{key,streams:[],adapters:new Set(),minAdapter:Infinity});
    const group=groups.get(key);
    group.streams.push(stream);
    const adapter=Number(stream.dvb_adapter);
    if(Number.isInteger(adapter)&&adapter>=0) {
      group.adapters.add(adapter);
      group.minAdapter=Math.min(group.minAdapter,adapter);
    }
  }
  const sorted=[...groups.values()].sort((a,b)=>a.minAdapter-b.minAdapter||
    a.key.localeCompare(b.key));
  for(const group of sorted) group.streams.sort(sortDvbCardStreams);
  return {cards:sorted,network};
}

function streamIsTerrestrialDvb(stream) {
  if (stream?.dvb_input !== true) return false;
  const uri=String(stream.input_uri||'');
  const question=uri.indexOf('?');
  const params=new URLSearchParams(question<0?'':uri.slice(question+1));
  const delivery=String(params.get('delivery_system')||'dvb-s2').toLowerCase();
  return delivery==='dvb-t'||delivery==='dvb-t2';
}
function streamSatelliteTransponderInfo(stream) {
  if (stream?.dvb_input !== true || streamIsTerrestrialDvb(stream)) return null;
  const uri=String(stream.input_uri||'');
  const question=uri.indexOf('?');
  const params=new URLSearchParams(question<0?'':uri.slice(question+1));
  const adapter=Number(stream.dvb_adapter);
  const frontend=Number(stream.dvb_frontend);
  const frequency=Number(params.get('frequency_khz'));
  const symbolRate=Number(params.get('symbol_rate'));
  const polarity=String(params.get('polarity')||'').toUpperCase();
  const delivery=String(params.get('delivery_system')||'dvb-s2').toLowerCase();
  const isi=Number(params.get('stream_id')??stream.dvb_stream_id??-1);
  const diseqc=Number(params.get('diseqc_source')??stream.dvb_diseqc_source??-1);
  const unicableMode=String(params.get('unicable_mode')||stream.dvb_unicable_mode||'none');
  const unicablePosition=Number(params.get('unicable_position')??stream.dvb_unicable_position??0);
  const frontendLabel='A'+(Number.isInteger(adapter)&&adapter>=0?adapter:'?')+
    '/FE'+(Number.isInteger(frontend)&&frontend>=0?frontend:'?');
  const nit=String(stream.dvb_nit_network_name||'').trim().slice(0,80);
  const orbit=String(stream.dvb_nit_orbital_position||'').trim().slice(0,30);
  const manual=String(params.get('satellite_name')||'').trim().slice(0,80);
  const satellite=nit ? nit+(orbit&&!nit.includes(orbit)?' · '+orbit:'') : (orbit||manual);
  const valid=params.has('frequency_khz')&&params.has('symbol_rate')&&
    params.has('polarity')&&Number.isInteger(frequency)&&
    frequency>=900000&&frequency<=14000000&&
    Number.isFinite(symbolRate)&&symbolRate>=100&&symbolRate<=60000&&
    /^[HV]$/.test(polarity);
  const extra=Number.isInteger(isi)&&isi>=0?' · ISI '+isi:'';
  // Do not guess a transponder when the configured RF data is missing.
  const title=(satellite?satellite+' · ':'')+
    (valid?'TP '+Number((frequency/1000).toFixed(3))+' '+polarity+
      ' '+symbolRate+extra:'TP —')+' · '+frontendLabel;
  // Physical frontend, satellite selection and MIS form the tuning identity.
  // Different programmes/SIDs on the same TP deliberately share one group.
  const key=valid?JSON.stringify([
    adapter,frontend,delivery,frequency,polarity,symbolRate,
    Number.isInteger(isi)?isi:-1,
    unicableMode==='en50494'||unicableMode==='en50607'
      ? 'unicable:'+unicableMode+':'+unicablePosition
      : 'diseqc:'+diseqc
  ]):'unconfigured:'+String(stream.id);
  return {key,title};
}
// V602: identify DVB-T/T2 multiplexes by the exact physical frontend and
// RF/PLP settings, not by channel SID. Multiple programmes share one MUX.
function streamTerrestrialMultiplexInfo(stream){
  if(!streamIsTerrestrialDvb(stream))return null;
  const uri=String(stream.input_uri||'');
  const q=uri.indexOf('?');
  const params=new URLSearchParams(q<0?'':uri.slice(q+1));
  const adapter=Number(stream.dvb_adapter), frontend=Number(stream.dvb_frontend);
  const frequency=Number(params.get('frequency_khz'));
  const bandwidth=Number(params.get('bandwidth_hz')||8000000);
  const delivery=String(params.get('delivery_system')||'').toLowerCase();
  const plp=Number(params.get('stream_id')??stream.dvb_stream_id??-1);
  const valid=Number.isInteger(adapter)&&adapter>=0&&
    Number.isInteger(frontend)&&frontend>=0&&
    params.has('frequency_khz')&&Number.isInteger(frequency)&&
    frequency>=42000&&frequency<=1002000&&
    [1712000,5000000,6000000,7000000,8000000,10000000].includes(bandwidth)&&
    Number.isInteger(plp)&&plp>=-1&&plp<=255&&
    (delivery==='dvb-t2'||delivery==='dvb-t'&&plp===-1);
  const freqMHz=Number((frequency/1000).toFixed(3));
  const label='A'+(Number.isInteger(adapter)?adapter:'?')+
    '/FE'+(Number.isInteger(frontend)?frontend:'?');
  const title=valid?'MUX '+freqMHz+' MHz · '+
    (bandwidth/1000000)+' MHz · '+delivery.toUpperCase()+
    (plp>=0?' · PLP '+plp:'')+' · '+label
    :'MUX — · '+label;
  const key=valid?JSON.stringify([adapter,frontend,delivery,frequency,bandwidth,plp]):
    'unconfigured:'+String(stream.id);
  return {key,title,valid};
}
function makeTerrestrialMultiplexGroups(streams){
  const groups=new Map(),other=[];
  for(const stream of streams){
    const info=streamTerrestrialMultiplexInfo(stream);
    if(!info){other.push(stream);continue;}
    if(!groups.has(info.key))
      groups.set(info.key,{key:info.key,title:info.title,valid:info.valid,streams:[]});
    groups.get(info.key).streams.push(stream);
  }
  const multiplexes=[...groups.values()].sort((a,b)=>
    a.title.localeCompare(b.title,language,{numeric:true,sensitivity:'base'})||
    a.key.localeCompare(b.key));
  for(const group of multiplexes)group.streams.sort(sortDvbCardStreams);
  return {multiplexes,other};
}
function makeSatelliteTransponderGroups(streams) {
  const groups=new Map();
  const terrestrial=[];
  for(const stream of streams) {
    const info=streamSatelliteTransponderInfo(stream);
    if(!info){terrestrial.push(stream);continue;}
    if(!groups.has(info.key))groups.set(info.key,{key:info.key,title:info.title,streams:[]});
    groups.get(info.key).streams.push(stream);
  }
  const transponders=[...groups.values()].sort((a,b)=>
    a.title.localeCompare(b.title,language,{numeric:true,sensitivity:'base'})||
    a.key.localeCompare(b.key));
  for(const group of transponders)group.streams.sort(sortDvbCardStreams);
  terrestrial.sort(sortDvbCardStreams);
  return {transponders,terrestrial};
}
function streamInputNetworkGroup(stream) {
  // Classify the CONFIGURED primary input, not a backup URI that can change
  // at runtime. This keeps tile groups stable during source failover.
  const raw=String(stream?.input_uri||'').trim();
  let hostname='';
  try {
    const uri=/^[a-z][a-z0-9+.-]*:\/\//i.test(raw)?raw:'udp://'+raw;
    hostname=String(new URL(uri).hostname||'').replace(/^\[|\]$/g,'').toLowerCase();
  } catch (_) { /* Raw paths and unsupported endpoints have no IP subnet. */ }
  const octets=hostname.split('.');
  if(octets.length===4&&octets.every(part=>
    /^\d{1,3}$/.test(part)&&Number(part)>=0&&Number(part)<=255)) {
    const subnet=octets.slice(0,3).map(Number).join('.')+'.0/24';
    return {key:'ipv4:'+subnet,title:subtitleUiTriText(
      'Подсеть ','Subnet ','Podmreža ')+subnet};
  }
  if(hostname.includes(':')) {
    // WHATWG URL.hostname normalizes IPv6 into hexadecimal groups. Expand
    // '::' to identify the exact high 64 bits, without DNS or network calls.
    const halves=hostname.split('::');
    if(halves.length<=2) {
      const left=halves[0]?halves[0].split(':'):[];
      const right=halves.length===2&&halves[1]?halves[1].split(':'):[];
      const missing=8-left.length-right.length;
      const segments=halves.length===2
        ? [...left,...Array(Math.max(0,missing)).fill('0'),...right]
        : left;
      if(segments.length===8&&segments.every(s=>/^[0-9a-f]{1,4}$/.test(s))) {
        const prefix=segments.slice(0,4).map(s=>Number.parseInt(s,16).toString(16)).join(':')+'::/64';
        return {key:'ipv6:'+prefix,title:subtitleUiTriText(
          'Подсеть ','Subnet ','Podmreža ')+prefix};
      }
    }
  }
  if(hostname&&/^[a-z0-9.-]+$/.test(hostname))
    return {key:'dns:'+hostname,title:'DNS: '+hostname};
  return {key:'other',title:subtitleUiTriText(
    'Другие входы (без IP-подсети)','Other inputs (no IP subnet)',
    'Ostali ulazi (bez IP podmreže)')};
}
function makeNetworkInputGroups(streams) {
  const groups=new Map();
  for(const stream of streams) {
    const info=streamInputNetworkGroup(stream);
    if(!groups.has(info.key))groups.set(info.key,{key:info.key,title:info.title,streams:[]});
    groups.get(info.key).streams.push(stream);
  }
  const result=[...groups.values()].sort((a,b)=>{
    const rank=key=>key.startsWith('ipv4:')?0:key.startsWith('ipv6:')?1:
      key.startsWith('dns:')?2:3;
    return rank(a.key)-rank(b.key)||
      a.title.localeCompare(b.title,language,{numeric:true,sensitivity:'base'});
  });
  for(const group of result)
    group.streams.sort((a,b)=>String(a.name||a.id).localeCompare(
      String(b.name||b.id),language,{numeric:true,sensitivity:'base'}));
  return result;
}
// Sort tiles by the configured PRIMARY input host, not a backup/failover URI.
// IPv4 and IPv6 compare numerically, then DNS names and non-network sources.
function inputHostSortKey(stream) {
  const raw=String(stream?.input_uri||'').trim();
  let host='';
  try {
    // udp://@239.x.x.x is multicast input syntax; the @ is not part of the IP.
    const uri=/^[a-z][a-z0-9+.-]*:\/\//i.test(raw)?raw:'udp://'+raw;
    host=String(new URL(uri).hostname||'').replace(/^\[|\]$/g,'').toLowerCase();
  } catch (_) { /* Keep malformed/local input sources at the end. */ }
  const ipv4=host.split('.');
  if(ipv4.length===4&&ipv4.every(p=>/^\d{1,3}$/.test(p)&&Number(p)<=255))
    return {kind:0,bytes:ipv4.map(Number),host};
  if(host.includes(':')) {
    const halves=host.split('::');
    const left=halves[0]?halves[0].split(':'):[];
    const right=halves.length===2&&halves[1]?halves[1].split(':'):[];
    const missing=8-left.length-right.length;
    const groups=halves.length===2?[...left,...Array(Math.max(0,missing)).fill('0'),...right]:left;
    if(halves.length<=2&&missing>=0&&groups.length===8&&
       groups.every(p=>/^[0-9a-f]{1,4}$/.test(p))) {
      const bytes=groups.flatMap(p=>[Number.parseInt(p,16)>>8,Number.parseInt(p,16)&255]);
      return {kind:1,bytes,host};
    }
  }
  if(host&&/^[a-z0-9.-]+$/.test(host))return {kind:2,bytes:[],host};
  return {kind:3,bytes:[],host:raw.toLowerCase()};
}
function sortNetworkInputStreams(streams) {
  const keyed=streams.map((stream,index)=>({stream,index,key:inputHostSortKey(stream)}));
  keyed.sort((a,b)=>{
    if(a.key.kind!==b.key.kind)return a.key.kind-b.key.kind;
    if(a.key.kind<2) {
      for(let i=0;i<a.key.bytes.length;i++)
        if(a.key.bytes[i]!==b.key.bytes[i])
          return a.key.bytes[i]-b.key.bytes[i];
    }
    return a.key.host.localeCompare(b.key.host,'en',{numeric:true})||
      String(a.stream.name||a.stream.id).localeCompare(
        String(b.stream.name||b.stream.id),language,{numeric:true,sensitivity:'base'})||
      a.index-b.index;
  });
  return keyed.map(item=>item.stream);
}
// V538 TRANSPONDER SCAN ACTION BEGIN
let transponderGroupScanBusy=false;
function findTransponderGroupForScan(key,streams) {
  if(typeof key!=='string'||(!key.startsWith('tp:')&&!key.startsWith('tt:')))
    return null;
  const cards=makeDvbCardGroups(streams||[]).cards;
  for(const card of cards){
    if(key.startsWith('tp:')){
      const grouped=makeSatelliteTransponderGroups(card.streams);
      for(const tp of grouped.transponders)
        if('tp:'+card.key+':'+tp.key===key)return tp;
    }else{
      const grouped=makeTerrestrialMultiplexGroups(card.streams);
      for(const mux of grouped.multiplexes)
        if('tt:'+card.key+':'+mux.key===key)return mux;
    }
  }
  return null;
}
function transponderScanTuneFromStream(stream) {
  const terrestrial=streamTerrestrialMultiplexInfo(stream);
  if(terrestrial){
    if(!terrestrial.valid)return null;
    const raw=String(stream.input_uri||'');
    const question=raw.indexOf('?');
    const params=new URLSearchParams(question<0?'':raw.slice(question+1));
    const frequency=Number(params.get('frequency_khz'));
    return {
      adapter:Number(stream.dvb_adapter),frontend:Number(stream.dvb_frontend),
      frequency_mhz:frequency/1000,
      bandwidth_hz:Number(params.get('bandwidth_hz')||8000000),
      delivery_system:params.get('delivery_system'),
      modulation:params.get('modulation')||'auto',
      fec:params.get('fec')||'auto',
      stream_id:Number(params.get('stream_id')??stream.dvb_stream_id??-1),
      satellite_name:params.get('satellite_name')||stream.dvb_nit_network_name||''
    };
  }
  const info=streamSatelliteTransponderInfo(stream);
  if(!info||info.key.startsWith('unconfigured:'))return null;
  const raw=String(stream.input_uri||'');
  const question=raw.indexOf('?');
  const params=new URLSearchParams(question<0?'':raw.slice(question+1));
  const adapter=Number(stream.dvb_adapter),frontend=Number(stream.dvb_frontend);
  const frequency=Number(params.get('frequency_khz'));
  const symbolRate=Number(params.get('symbol_rate'));
  const polarity=String(params.get('polarity')||'').toUpperCase();
  if(!Number.isInteger(adapter)||adapter<0||!Number.isInteger(frontend)||frontend<0||
     !Number.isInteger(frequency)||frequency<900000||frequency>14000000||
     !Number.isFinite(symbolRate)||symbolRate<100||symbolRate>60000||
     !/^[HV]$/.test(polarity))return null;
  const numberField=(key,fallback)=> {
    const value=params.get(key);
    return value===null?fallback:Number(value);
  };
  return {
    adapter,frontend,frequency_mhz:frequency/1000,symbol_rate:symbolRate,polarity,
    delivery_system:params.get('delivery_system')||'dvb-s2',
    modulation:params.get('modulation')||'auto',
    fec:params.get('fec')||'auto',
    stream_id:numberField('stream_id',Number(stream.dvb_stream_id??-1)),
    diseqc_source:numberField('diseqc_source',Number(stream.dvb_diseqc_source??-1)),
    unicable_mode:params.get('unicable_mode')||stream.dvb_unicable_mode||'none',
    unicable_user_band:numberField('unicable_user_band',Number(stream.dvb_unicable_user_band??0)),
    unicable_frequency_mhz:numberField('unicable_frequency_khz',
      Number(stream.dvb_unicable_frequency_khz??1210000))/1000,
    unicable_position:numberField('unicable_position',
      Number(stream.dvb_unicable_position??0)),
    unicable_pin:numberField('unicable_pin',Number(stream.dvb_unicable_pin??-1)),
    lnb_lof1_mhz:numberField('lnb_lof1_khz',9750000)/1000,
    lnb_lof2_mhz:numberField('lnb_lof2_khz',10600000)/1000,
    lnb_slof_mhz:numberField('lnb_slof_khz',11700000)/1000,
    satellite_name:params.get('satellite_name')||
      stream.dvb_nit_network_name||''
  };
}
function transponderFrontendEquals(stream,tune) {
  return stream?.dvb_input===true &&
    Number(stream.dvb_adapter)===tune.adapter &&
    Number(stream.dvb_frontend)===tune.frontend;
}
async function beginTransponderGroupScan(key){
  if(transponderGroupScanBusy)return false;
  const group=findTransponderGroupForScan(key,state.streams||[]);
  if(!group || !group.streams.length){
    uiError(tileLayoutText('Транспондер или мультиплекс не найден',
      'Transponder or multiplex not found','Transponder ili multipleks nije pronađen',
      'Transponder oder Multiplex nicht gefunden'));
    return false;
  }
  const tune=transponderScanTuneFromStream(group.streams[0]);
  if(!tune){
    uiError(tileLayoutText('Параметры DVB-тюнера неполные',
      'DVB tuning parameters are incomplete',
      'Parametri DVB podešavanja nisu potpuni',
      'DVB-Abstimmungsparameter sind unvollständig'));
    return false;
  }
  const ids=new Set(group.streams.map(s=>String(s.id)));
  // Another transponder sharing the same physical tuner must never be
  // stopped implicitly; even an OnDemand channel can restart via a viewer.
  const other=(state.streams||[]).filter(s=>
    transponderFrontendEquals(s,tune)&&!ids.has(String(s.id))&&
    (s.active===true||s.stop_pending===true));
  if(other.length){
    uiError(subtitleUiTriText(
      'Этот тюнер занят другими плитками. Остановите их отдельно: ',
      'The tuner is used by other tiles. Stop them separately: ',
      'Tuner koriste druge pločice. Zaustavite ih zasebno: ')+
      other.map(s=>s.name||s.id).join(', '));
    return false;
  }
  const active=group.streams.filter(s=>s.active===true||s.stop_pending===true);
  const confirmed=window.confirm(key.startsWith('tt:')?tileLayoutText(
    'Остановить '+active.length+' из '+group.streams.length+
      ' плиток мультиплекса «'+group.title+'» и открыть редактор DVB-T/T2? Вещание этих каналов прервётся.',
    'Stop '+active.length+' of '+group.streams.length+
      ' tiles on multiplex “'+group.title+'” and open the DVB-T/T2 editor? Their broadcast will be interrupted.',
    'Zaustaviti '+active.length+' od '+group.streams.length+
      ' pločica multipleksa „'+group.title+'” i otvoriti DVB-T/T2 uređivač? Emitiranje će se prekinuti.',
    active.length+' von '+group.streams.length+
      ' Kacheln des Multiplexes „'+group.title+'“ stoppen und DVB-T/T2-Editor öffnen? Die Übertragung wird unterbrochen.')
    :subtitleUiTriText(
    'Остановить '+active.length+' из '+group.streams.length+
      ' плиток транспондера «'+group.title+'» и открыть редактор выбранного транспондера? Вещание этих каналов прервётся.',
    'Stop '+active.length+' of '+group.streams.length+
      ' tiles on “'+group.title+'” and open the selected transponder editor? Their broadcast will be interrupted.',
    'Zaustaviti '+active.length+' od '+group.streams.length+
      ' pločica na transponderu „'+group.title+'” i otvoriti uređivač transpondera? Emitiranje će se prekinuti.'));
  if(!confirmed)return false;
  transponderGroupScanBusy=true;
  try{
    for(const stream of active){
      const response=await fetchJson('/api/stop-stream',{
        method:'POST',headers:{'Content-Type':'application/json'},
        body:JSON.stringify({id:stream.id})
      },15000);
      if(response.result!=='ok')
        throw Error((stream.name||stream.id)+': '+(response.error||'Stop failed'));
    }
    // Queued Stop != completed Stop. Wait for all generations to release the
    // frontend before the scan modal can issue its first signal probe.
    const deadline=Date.now()+30000;
    let ready=false;
    let lastPollTimeout=false;
    while(Date.now()<deadline){
      let live;
      try{
        live=await fetchJson('/api/state',{cache:'no-store'},6000);
        lastPollTimeout=false;
      }catch(error){
        // A single slow state snapshot during DVB/CAM shutdown must not
        // abort the confirmed stop flow; do not open the editor blindly.
        if(!/timeout|timed out|abort/i.test(String(error?.message||error)))throw error;
        lastPollTimeout=true;
        await new Promise(resolve=>setTimeout(resolve,600));
        continue;
      }
      const current=live.streams||[];
      const waiting=current.some(s=>ids.has(String(s.id))&&
        (s.active===true||s.stop_pending===true));
      const foreign=current.some(s=>transponderFrontendEquals(s,tune)&&
        !ids.has(String(s.id))&&(s.active===true||s.stop_pending===true));
      if(foreign)throw Error(subtitleUiTriText(
        'Другой канал занял выбранный тюнер','Another channel occupied the tuner',
        'Drugi kanal zauzeo je odabrani tuner'));
      if(!waiting){
        const devices=await fetchJson('/api/dvb-adapters',{cache:'no-store'},6000);
        const frontend=(devices.adapters||[]).find(d=>
          Number(d.adapter)===tune.adapter&&Number(d.frontend)===tune.frontend);
        if(!frontend)throw Error(subtitleUiTriText('Тюнер не найден','Tuner not found',
          'Tuner nije pronađen'));
        if(frontend.external_in_use===true)
          throw Error(subtitleUiTriText('Тюнер занят другой программой',
            'Tuner is occupied by another application',
            'Tuner koristi druga aplikacija'));
        // 'configured_streams' remains non-zero on stopped DVB tiles:
        // that is not an active kernel owner, and must not block a scan.
        ready=frontend.frontend_active!==true &&
          Number(frontend.consumers||0)===0;
        if(ready)break;
      }
      await new Promise(resolve=>setTimeout(resolve,600));
    }
    if(!ready)throw Error(lastPollTimeout ? subtitleUiTriText(
      'Сервер не отвечает на /api/state после остановки плиток. Проверьте журнал сервера; редактор не открыт.',
      'Server did not answer /api/state after stopping tiles. Check server logs; editor was not opened.',
      'Poslužitelj ne odgovara na /api/state nakon zaustavljanja pločica. Provjerite zapisnike; uređivač nije otvoren.'
    ) : subtitleUiTriText(
      'Остановка не завершена: тюнер ещё занят. Редактор не открыт.',
      'Stop not completed: tuner still busy. Editor was not opened.',
      'Zaustavljanje nije završeno: tuner je zauzet. Uređivač nije otvoren.'));
    // The actual selected group/IDs go to the editor; never use the
    // adapter default or an unrelated transponder with a similar frequency.
    openAddChannelModal({...tune,group_key:key,stream_ids:group.streams.map(s=>String(s.id))});
    fetchState();
    return true;
  }catch(error){
    uiError(error?.message||String(error));
    fetchState();
    return false;
  }finally{
    transponderGroupScanBusy=false;
  }
}
// V538 TRANSPONDER SCAN ACTION END

function rememberInputSubgroup(key,open) {
  inputSubgroupOpen[key]=open;
  try {
    const keys=Object.keys(inputSubgroupOpen);
    if(keys.length>256)for(const old of keys.slice(0,keys.length-256))
      delete inputSubgroupOpen[old];
    localStorage.setItem(inputSubgroupStorageKey,JSON.stringify(inputSubgroupOpen));
  }catch(_){ /* Groups still toggle without persistent storage. */ }
}
// Main-card title edits the selected terrestrial adapter. Where a physical
// card has more than one RF/PLP multiplex, choose exactly one before asking to
// stop streams; never silently retune the first frontend in the card.
function editTerrestrialAdapterGroup(cardKey){
  const card=makeDvbCardGroups(state.streams||[]).cards.find(c=>c.key===cardKey);
  if(!card)return;
  const groups=makeTerrestrialMultiplexGroups(card.streams).multiplexes;
  if(!groups.length)return;
  if(groups.length===1){
    void beginTransponderGroupScan('tt:'+card.key+':'+groups[0].key);
    return;
  }
  const title=tileLayoutText('Выберите мультиплекс DVB-T/T2',
    'Choose a DVB-T/T2 multiplex','Odaberite DVB-T/T2 multipleks',
    'DVB-T/T2-Multiplex auswählen');
  const hint=tileLayoutText('Выберите точную частоту и PLP адаптера для редактирования.',
    'Select the adapter’s exact frequency and PLP to edit.',
    'Odaberite točnu frekvenciju i PLP adaptera za uređivanje.',
    'Frequenz und PLP des Adapters zum Bearbeiten auswählen.');
  openModal('<h2>'+title+'</h2><p>'+hint+'</p>'+
    '<div id="terrestrialMuxChoices" class="terrestrial-mux-choices"></div>');
  const container=document.getElementById('terrestrialMuxChoices');
  if(!container)return;
  for(const mux of groups){
    const button=document.createElement('button');
    button.type='button';
    button.className='button-secondary';
    button.textContent=mux.title;
    button.addEventListener('click',()=>{
      closeModal();
      void beginTransponderGroupScan('tt:'+card.key+':'+mux.key);
    });
    container.appendChild(button);
  }
}
function addInputSubgroup(parent,key,title,streams,parents,orderedStreams) {
  const details=document.createElement('details');
  details.className='input-subgroup';
  details.dataset.subgroupKey=key;
  // Unlike the existing card (collapsed by default), keep tiles visible by
  // default so enabling subgrouping does not hide working network streams.
  details.open=inputSubgroupOpen[key]!==false;
  const summary=document.createElement('summary');
  const heading=document.createElement('strong');
  heading.className='input-subgroup-title';
  heading.textContent=title;
  heading.title=title;
  const count=document.createElement('span');
  count.className='input-subgroup-count';
  count.dataset.subgroupCount='1';
  count.textContent=streams.filter(s=>s.active).length+'/'+streams.length+' '+t('cardActive');
  if(key.startsWith('tp:')||key.startsWith('tt:')) {
    details.classList.add('tp-edit-subgroup');
    // Editing is ONLY on the transponder title. Native summary handles
    // clicks on meters, status, centered arrow and empty space.
    const editRow=document.createElement('button');
    editRow.type='button';
    editRow.className='tp-edit-row';
    editRow.dataset.tpEditRow='1';
    editRow.title=key.startsWith('tt:')?tileLayoutText(
      'Редактировать DVB-T/T2 мультиплекс после остановки каналов',
      'Edit DVB-T/T2 multiplex after stopping channels',
      'Uredi DVB-T/T2 multipleks nakon zaustavljanja kanala',
      'DVB-T/T2-Multiplex nach Stoppen der Kanäle bearbeiten'):
      subtitleUiTriText(
        'Редактировать транспондер после остановки каналов',
        'Edit transponder after stopping channels',
        'Uredi transponder nakon zaustavljanja kanala');
    editRow.setAttribute('aria-label',editRow.title+': '+title);
    editRow.addEventListener('click',event=>{
      event.preventDefault();
      event.stopPropagation();
      beginTransponderGroupScan(key);
    });
    heading.dataset.tpScanTitle='1';
    const meters=document.createElement('span');
    meters.className='dvb-card-meters';
    meters.dataset.tpMeters='1';
    editRow.append(heading);
    const spoilerSpace=document.createElement('span');
    spoilerSpace.className='tp-spoiler-space';
    spoilerSpace.setAttribute('aria-hidden','true');
    // Keep live frontend signal/quality and channel count visible, but
    // separate from the edit button, as in Server Cluster.
    const status=document.createElement('span');
    status.className='tp-spoiler-status';
    status.append(meters,count);
    summary.title=subtitleUiTriText(
      'Нажмите на название для редактирования, на стрелку или пустое место для раскрытия плиток',
      'Click the title to edit, or the arrow/empty area to expand or collapse tiles',
      'Kliknite naziv za uređivanje, a strelicu ili prazno područje za otvaranje i zatvaranje pločica');
    summary.append(editRow,spoilerSpace,status);
  }else{
    summary.append(heading,count);
  }
  const grid=document.createElement('div');
  grid.className='tile-grid input-subgroup-tiles';
  details.append(summary,grid);
  details.addEventListener('toggle',()=>{if(!tileSearchQuery)rememberInputSubgroup(key,details.open);});
  parent.appendChild(details);
  for(const stream of streams) {
    parents.set(String(stream.id),grid);
    orderedStreams.push(stream);
  }
}
function updateInputSubgroupCounts(tiles) {
  const byId=new Map((state.streams||[]).map(s=>[String(s.id),s]));
  for(const details of tiles.querySelectorAll('.input-subgroup[data-subgroup-key]')) {
    let active=0,total=0;
    for(const tile of details.querySelectorAll('.tile[data-stream-id]')) {
      const stream=byId.get(tile.dataset.streamId);
      if(!stream)continue;
      ++total;
      if(stream.active===true)++active;
    }
    const count=details.querySelector('[data-subgroup-count]');
    if(count)count.textContent=active+'/'+total+' '+t('cardActive');
    // Top-level satellite TP groups show live frontend signal and quality.
    if(details.dataset.subgroupKey.startsWith('tp:') ||
       details.dataset.subgroupKey.startsWith('tt:')) {
      const streams=[...details.querySelectorAll('.tile[data-stream-id]')]
        .map(tile=>byId.get(tile.dataset.streamId)).filter(Boolean);
      const container=details.querySelector('[data-tp-meters]');
      if(container)renderDvbFrontendMeters(container,{streams},
        details.querySelector('.input-subgroup-title')?.textContent||'');
    }
  }
}
function dvbCardFrontendEntries(group) {
  // Group by the real physical frontend, never by service/channel count.
  const byFrontend=new Map();
  for (const stream of group.streams) {
    const adapter=Number(stream.dvb_adapter), frontend=Number(stream.dvb_frontend);
    if (!Number.isInteger(adapter) || !Number.isInteger(frontend)) continue;
    const key=adapter+':'+frontend;
    if (!byFrontend.has(key))
      byFrontend.set(key,{key,adapter,frontend,labels:new Set(),streams:[]});
    const entry=byFrontend.get(key);
    entry.streams.push(stream);
    const inputUri=String(stream.input_uri || '');
    const question=inputUri.indexOf('?');
    const params=new URLSearchParams(question<0 ? '' : inputUri.slice(question+1));
    // Unlike manually configured labels, the original V216 card caption is
    // always available. Keep satellite_name strictly optional for old channels.
    const nitNetwork=String(stream.dvb_nit_network_name || '').trim().slice(0,80);
    const nitOrbit=String(stream.dvb_nit_orbital_position || '').trim().slice(0,30);
    const manual=String(params.get('satellite_name') || '').trim().slice(0,80);
    // Use live NIT actual metadata first; never derive satellite names from RF.
    const satellite=nitNetwork ? nitNetwork+(nitOrbit && !nitNetwork.includes(nitOrbit) ? ' · '+nitOrbit : '')
      : (nitOrbit || manual);
    const frequency=Number(params.get('frequency_khz')) / 1000;
    const system=String(params.get('delivery_system')||'dvb-s2').toLowerCase();
    const terrestrial=system==='dvb-t'||system==='dvb-t2';
    const symbolRate=Number(params.get('symbol_rate'));
    const polarity=String(params.get('polarity') || '').toUpperCase();
    const bandwidth=Number(params.get('bandwidth_hz')||8000000);
    // Display only real configured RF values. Never infer from form defaults.
    const validSatellite=params.has('frequency_khz') && params.has('symbol_rate') &&
      params.has('polarity') && Number.isFinite(frequency) &&
      frequency >= 900 && frequency <= 14000 &&
      Number.isFinite(symbolRate) && symbolRate >= 100 &&
      symbolRate <= 60000 && /^[HV]$/.test(polarity);
    const validTerrestrial=params.has('frequency_khz') && Number.isFinite(frequency) &&
      frequency>=42 && frequency<=1002 &&
      [1712000,5000000,6000000,7000000,8000000,10000000].includes(bandwidth);
    const tp=terrestrial
      ? (validTerrestrial?'MUX '+Number(frequency.toFixed(3))+' MHz · '+(bandwidth/1000000)+' MHz BW':'MUX —')
      : (validSatellite?'TP '+Number(frequency.toFixed(3))+' '+polarity+' '+symbolRate:'TP —');
    entry.labels.add((satellite ? satellite+' · ' : '')+tp);
  }
  return [...byFrontend.values()].sort((a,b)=>a.adapter-b.adapter || a.frontend-b.frontend);
}
function dvbCardDisplayTitle(group) {
  // Preserve the V216 physical-card heading for DVB URIs that predate
  // satellite_name. That label was never an orbital satellite identification.
  const adapters=[...group.adapters].sort((a,b)=>a-b);
  const cardTitle=t('satelliteCard')+(adapters.length===1 ? ' '+adapters[0] : '');
  const frontends=dvbCardFrontendEntries(group);
  if (!frontends.length) return cardTitle;
  const unique=[...new Set(frontends.flatMap(fe=>[...fe.labels]))];
  const hasSatellite=frontends.some(fe=>[...fe.labels].some(label=>
    !label.startsWith('TP ') && !label.startsWith('MUX ')));
  if (unique.length===1)
    return (hasSatellite ? '' : cardTitle+' · ')+unique[0]+
      (frontends.length>1 ? ' · '+frontends.length+' FE' : '');
  return (hasSatellite ? '' : cardTitle+' · ')+
    frontends.map(fe=>'A'+fe.adapter+'/FE'+fe.frontend+': '+[...fe.labels].join(' / ')).join(' | ');
}
function dvbCardDisplayDevice(group) {
  const adapters=[...group.adapters].sort((a,b)=>a-b);
  const names=adapters.map(a=>'adapter'+a).join(', ');
  const hardware=group.key.startsWith('pci:')?'PCIe '+group.key.slice(4):
    group.key.startsWith('usb:')?'USB '+group.key.slice(4):'';
  return (hardware?hardware+' · ':'')+t('satelliteInputs')+': '+names;
}
function saveDvbCardGroupOpen() {
  try {
    // Keep only the most recent 128 physical card identities.
    const keys=Object.keys(dvbCardGroupOpen);
    if(keys.length>128) for(const key of keys.slice(0,keys.length-128))
      delete dvbCardGroupOpen[key];
    localStorage.setItem(dvbCardGroupStorageKey,JSON.stringify(dvbCardGroupOpen));
  } catch (_) { /* Keeping the current collapse state is still possible. */ }
}
function renderDvbFrontendMeters(container,group,title) {
    const entries=dvbCardFrontendEntries(group);
    const fragment=document.createDocumentFragment();
    const multi=entries.length>1;
    for (const entry of entries) {
      // Prefer a currently active DVB consumer that returned a real frontend
      // measurement. A missing reading is never interpreted as zero.
      const sorted=[...entry.streams].sort((a,b)=>{
        // A transponder group may have many services on one frontend. Prefer
        // the live, currently tuned service with a confirmed lock or active
        // transport rather than the first configured (idle) service.
        const rank=s=>Number(s.active===true && !s.using_backup && s.dvb_locked===true)*16+
          Number(s.active===true && !s.using_backup && s.dvb_transport_recent===true)*8+
          Number(s.active===true && !s.using_backup && s.dvb_signal_available===true)*4+
          Number(s.active===true && !s.using_backup)*2+Number(s.dvb_signal_available===true);
        return rank(b)-rank(a);
      });
      const stream=sorted[0] || {};
      const available=stream.active===true && !stream.using_backup && stream.dvb_signal_available===true;
      const locked=available && stream.dvb_locked===true;
      const lockInferred=locked && stream.dvb_lock_inferred_from_ts===true;
      const meter=document.createElement('span');
      meter.className='dvb-card-fe';
      if (lockInferred) meter.title=uiBiText(
        'Приём TS активен; FE_READ_STATUS не подтвердил LOCK',
        'TS packets flowing; FE_READ_STATUS did not confirm LOCK');
      if (multi) {
        const fe=document.createElement('span');
        fe.className='dvb-card-fe-name';
        fe.textContent='A'+entry.adapter+'/FE'+entry.frontend;
        meter.appendChild(fe);
      }
      const drawBar=(kind,value,estimated=false)=>{
        const numeric=Number(value);
        const valid=available && Number.isFinite(numeric);
        const level=valid ? Math.max(0,Math.min(100,numeric)) : 0;
        const bar=document.createElement('span');
        bar.className='dvb-card-meter';
        const fill=document.createElement('span');
        fill.className='dvb-card-meter-fill';
        fill.style.width=valid ? level+'%' : '0%';
        fill.style.background=valid ? dvbMeterColor(level,locked) : 'rgba(255,255,255,.12)';
        const label=document.createElement('span');
        label.className='dvb-card-meter-label';
        label.textContent=(kind==='signal' ? 'S' : (estimated ? 'Q~' : 'Q'))+
          ' '+(valid ? Math.round(level)+'%' : '—');
        bar.title=estimated ? subtitleUiTriText(
          'Оценка качества без CNR/SNR','Quality estimated without CNR/SNR',
          'Procjena kvalitete bez CNR/SNR') : '';
        bar.append(fill,label);
        return bar;
      };
      meter.append(drawBar('signal',stream.dvb_signal),
        drawBar('quality',stream.dvb_quality,stream.dvb_quality_estimated===true));
      fragment.appendChild(meter);
    }
    container.replaceChildren(fragment);
    container.title=title;
}
function updateDvbCardGroupCounts(tiles) {
  const groups=makeDvbCardGroups(state.streams || []).cards;
  const byKey=new Map(groups.map(group=>[group.key,group]));
  for (const details of tiles.querySelectorAll('.dvb-card-group[data-card-key]')) {
    const group=byKey.get(details.dataset.cardKey);
    if (!group) continue;
    const count=details.querySelector('[data-card-count]');
    if (count) count.textContent=group.streams.filter(stream=>stream.active).length+
      '/'+group.streams.length+' '+t('cardActive');
    const title=details.querySelector('.dvb-card-title');
    if (title) {
      const value=dvbCardDisplayTitle(group);
      if (title.textContent!==value) title.textContent=value;
      title.title=value;
    }
    const container=details.querySelector('[data-card-meters]');
    if (!container) continue;
    renderDvbFrontendMeters(container,group,dvbCardDisplayDevice(group));
  }
}
function dvbMeterColor(value, locked) {
  if (!locked) return '#d9363e';
  if (value >= 65) return '#17c261';
  if (value >= 35) return '#ffb84d';
  return '#fb5f5f';
}
function updateDvbMeter(tile, kind, value, available, locked, estimated=false) {
  const fill = tile.querySelector(`[data-role="dvb-${kind}-fill"]`);
  const label = tile.querySelector(`[data-role="dvb-${kind}-label"]`);
  if (!fill || !label) return;
  const numeric = Math.max(0, Math.min(100, Number(value || 0)));
  const shown = available ? Math.round(numeric) : 0;
  fill.style.width = `${shown}%`;
  fill.style.background = available ? dvbMeterColor(numeric, locked) : 'rgba(255,255,255,.12)';
  const prefix = kind === 'signal' ? 'S' : (estimated ? 'Q~' : 'Q');
  label.textContent = `${prefix} ${available ? `${shown}%` : '—'}`;
  label.title = estimated
    ? (uiBiText('Оценка качества: frontend не отдаёт CNR/SNR', 'Estimated quality: frontend does not report CNR/SNR'))
    : '';
}
function diseqcSourceLabel(value) {
  const source = Number(value);
  if (!Number.isFinite(source) || source < 0) return uiBiText('Отключён','Disabled');
  if (source >= 0 && source < 4) return `${String.fromCharCode(65 + source)} (${source + 1})`;
  return String(source + 1);
}
function dvbTuneDetails(stream) {
  const input=String(stream?.input_uri||'');
  const idx=input.indexOf('?');
  const params=new URLSearchParams(idx>=0?input.slice(idx+1):'');
  const delivery=String(params.get('delivery_system')||'dvb-s2').toLowerCase();
  if (delivery==='dvb-t'||delivery==='dvb-t2') {
    const bw=Number(params.get('bandwidth_hz')||8000000);
    const plp=Number(params.get('stream_id')??-1);
    return delivery.toUpperCase()+' · BW '+(bw/1000000)+' MHz'+
      (delivery==='dvb-t2'?' · PLP '+(plp>=0?plp:uiBiText('Авто','Auto')):'');
  }
  const isi = Number(stream?.dvb_stream_id ?? -1);
  const mode = String(stream?.dvb_unicable_mode || 'none');
  const unicable = mode === 'en50494' || mode === 'en50607'
    ? ` · ${mode === 'en50494' ? 'EN50494' : 'EN50607'} · LNB ${Number(stream?.dvb_unicable_position ?? 0) + 1} · UB${Number(stream?.dvb_unicable_user_band ?? -1)} @ ${(Number(stream?.dvb_unicable_frequency_khz || 0)/1000).toFixed(0)} MHz`
    : ` · DiSEqC: ${diseqcSourceLabel(stream?.dvb_diseqc_source)}`;
  return `ISI: ${isi >= 0 ? isi : uiBiText('Авто','Auto')}${unicable}`;
}
function dvbFrontendDetails(stream) {
  const adapter = Number(stream?.dvb_adapter ?? 0);
  const frontend = Number(stream?.dvb_frontend ?? 0);
  const model = String(stream?.dvb_frontend_model || stream?.dvb_frontend_name || '').trim();
  const mode = Number(stream?.dvb_driver_mode ?? -1);
  return `/dev/dvb/adapter${adapter}/frontend${frontend}${model ? ` · ${model}` : ''}${mode >= 0 ? ` · Mode ${mode}` : ''}`;
}
// Client-only proof: the actual preview <video> reported decoded/presented
// frames. Never publish this as server decryption verification; evidence
// expires quickly and is tied to the current tile start generation.
const previewVideoEvidence = new Map();
window.addEventListener('dvbstreamer5:preview-video-frame', function (event) {
  const id = String(event && event.detail && event.detail.streamId || '');
  if (!id) return;
  const stream = streamById(id);
  if (!stream || !stream.active) return;
  previewVideoEvidence.set(id, {
    time: Date.now(), generation: Number(stream.running_started_mono_ms || 0)
  });
  // The browser has actually presented frames; update the tile immediately.
  if (typeof updateLiveTiles === 'function') updateLiveTiles();
});
function caDecodeInfo(stream) {
  if(Number.isInteger(stream?.hardware_ci_device)&&stream.hardware_ci_device>=0){const ci=stream.hardware_ci||{};return {cls:ci.forwarding?'partial':ci.status==='error'?'offline':'waiting',text:'Hardware CI',detail:caStreamStatusText(stream)};}
  const ciPlus = stream?.ci_plus_input === true;
  if (!stream?.conditional_access_client && !ciPlus) return {cls:'offline', text:'FTA', detail:'Не требуется'};
  const mode = String(stream.ca_decode_state || (stream.active ? 'waiting' : 'offline'));
  const scrambled = Number(stream.ca_output_scrambled_packets || 0);
  const payload = Number(stream.ca_output_payload_packets || 0);
  const clearPes = Number(stream.ca_output_clear_pes_starts || 0);
  const percent = Number(stream.ca_output_scrambled_percent || 0);
  const clientId = String(stream.id || '');
  const proof = previewVideoEvidence.get(clientId);
  const previewConfirmed = proof && stream.active &&
    Date.now() - proof.time <= 15000 &&
    proof.generation === Number(stream.running_started_mono_ms || 0);
  if (previewConfirmed && ['unverified', 'partial', 'viewer_pes_ok'].includes(mode) &&
      Number(stream.bitrate_out_kbps || 0) > 0) {
    return {cls:'clear', text:uiBiText('ДЕКОД: ОК', 'DECODE: OK'),
      detail:uiBiText('Видеокадры подтверждены превью', 'Video frames confirmed by preview')};
  }
  if (mode === 'viewer_pes_ok') return {cls:'clear',
    text:uiBiText('ДЕКОД: ОК', 'DECODE: OK'),
    detail:uiBiText('Открытые PES поступают, была активная клиентская сессия; проверка видеодекодера не выполнялась',
                    'Clear PES output and active client session observed; codec decode not verified')};
  if (mode === 'unverified') return {cls:'pes', text:uiBiText('ДЕКОД: PES', 'DECODE: PES'),
    detail:uiBiText('TSDecrypt: открытый PES, видеокадры не проверялись', 'TSDecrypt: clear PES, video frames not verified') + ` · PES ${clearPes}`};
  if (mode === 'partial') return {cls:'waiting', text:uiBiText('ДЕКОД: ЧАСТ.', 'DECODE: PARTIAL'),
    detail:uiBiText('Есть открытые PES и зашифрованные пакеты; проверьте видео', 'Clear PES and scrambled packets coexist; check video') + ` · PES ${clearPes} · ${percent.toFixed(1)}%`};
  if (mode === 'clear') return {cls:'clear', text:'ДЕКОД: ОК', detail:`ОТКРЫТ A/V · PES ${clearPes} · scrambled 0/${payload}`};
  if (mode === 'scrambled') return {cls:'scrambled', text:'ДЕКОД: НЕТ', detail:`ЗАКОДИРОВАН A/V · ${percent.toFixed(1)}% (${scrambled}/${payload})`};
  if (mode === 'invalid') return {cls:'scrambled', text:'ДЕКОД: НЕТ', detail:`A/V пакеты идут, но валидный открытый PES не найден (${payload} пак.)`};
  if (mode === 'offline') return {cls:'offline', text:'ДЕКОД: OFF', detail:'Канал остановлен'};
  return {cls:'waiting', text:'ДЕКОД: …', detail:'ОЖИДАНИЕ A/V ПАКЕТОВ'};
}

function formatEpgClock(timestamp) {
  const value = Number(timestamp || 0);
  if (!value) return '—';
  return new Date(value * 1000).toLocaleTimeString(
    language === 'ru' ? 'ru-RU' : (language === 'hr' ? 'hr-HR' : language === 'de' ? 'de-DE' : 'en-GB'),
    {hour:'2-digit', minute:'2-digit'});
}
function formatEpgDate(timestamp) {
  const value = Number(timestamp || 0);
  if (!value) return '—';
  return new Date(value * 1000).toLocaleDateString(
    language === 'ru' ? 'ru-RU' : (language === 'hr' ? 'hr-HR' : language === 'de' ? 'de-DE' : 'en-GB'),
    {day:'2-digit', month:'2-digit'});
}
function epgTileText(event, enabled=true, active=true) {
  if (!enabled) return '—';
  if (!event || !event.title) {
    if (!active) return uiBiText('Остановлен','Stopped');
    return uiBiText('Ожидание EIT…','Waiting for EIT…');
  }
  return `${formatEpgClock(event.start_utc)} · ${event.title}`;
}
// V203: The EPG is a passive, mouse-only overlay outside the tile DOM.
let epgHoverTile = null;
let epgHoverTooltip = null;
function epgHoverEventHtml(event, label, active) {
  const value = epgTileText(event, true, active);
  const description = event?.description ? `<div class="epg-hover-desc">${escapeHtmlValue(event.description)}</div>` : '';
  return `<div class="epg-hover-event"><div class="epg-hover-label">${label}</div><div class="epg-hover-value">${escapeHtmlValue(value)}</div>${description}</div>`;
}
let wisiEpgHoverToken = 0;
const wisiEpgHoverCache = new Map();
const wisiXmltvDisplayNames = new Map();
function wisiChannelDisplayName(sourceId, channelId, sid) {
  const key=String(sourceId||'')+'\\0'+String(channelId||'');
  const cached=wisiXmltvDisplayNames.get(key) ||
    (wisiXmltvCatalogBySource.get(sourceId)||[]).find(ch=>ch.id===channelId)?.name;
  return cached || wisiText('Канал','Channel','Kanal','Kanal')+' '+Number(sid||0);
}
function hideEpgHover() {
  ++wisiEpgHoverToken;
  epgHoverTile = null;
  if (epgHoverTooltip) {
    epgHoverTooltip.classList.remove('visible');
    epgHoverTooltip.setAttribute('aria-hidden', 'true');
  }
}
function positionEpgHoverBesideTile(tile) {
  if (!epgHoverTooltip || !tile) return;
  const rect=tile.getBoundingClientRect();
  const w=epgHoverTooltip.offsetWidth, h=epgHoverTooltip.offsetHeight;
  const gap=12, pad=12, vw=window.innerWidth, vh=window.innerHeight;
  const right=rect.right+gap, left=rect.left-w-gap;
  let x,y;
  // Prefer beside the tile, never on top of its action buttons.
  if(right+w<=vw-pad) {
    x=right;
    y=Math.max(pad,Math.min(vh-h-pad,rect.top));
  } else if(left>=pad) {
    x=left;
    y=Math.max(pad,Math.min(vh-h-pad,rect.top));
  } else {
    // Narrow screens: use a free area above or below the entire tile.
    const above=rect.top-h-gap, below=rect.bottom+gap;
    if(above>=pad || below+h<=vh-pad) {
      y=above>=pad ? above : below;
      x=Math.max(pad,Math.min(vw-w-pad,rect.left));
    } else {
      // No non-overlapping space exists: hide rather than block tile actions.
      epgHoverTooltip.classList.remove('visible');
      epgHoverTooltip.setAttribute('aria-hidden','true');
      return;
    }
  }
  epgHoverTooltip.style.left=Math.round(x)+'px';
  epgHoverTooltip.style.top=Math.round(y)+'px';
}
function showEpgHover(tile, stream=streamById(tile?.dataset.streamId)) {
  if (!tile || !stream || stream.epg_enabled !== true || !window.matchMedia('(hover:hover)').matches) {
    hideEpgHover();
    return;
  }
  if (!epgHoverTooltip) {
    epgHoverTooltip = document.createElement('div');
    epgHoverTooltip.className = 'epg-hover-tooltip';
    epgHoverTooltip.setAttribute('aria-hidden','true');
    document.body.appendChild(epgHoverTooltip);
  }
  epgHoverTile = tile;
  epgHoverTooltip.classList.remove('wisi-epg-tooltip');
  epgHoverTooltip.innerHTML =
    `<div class="epg-hover-heading">EPG · ${escapeHtmlValue(stream.name || stream.id)}</div>` +
    epgHoverEventHtml(stream.epg_now, uiBiText('Сейчас','Now'), !!stream.active) +
    epgHoverEventHtml(stream.epg_next, uiBiText('Далее','Next'), !!stream.active);
  epgHoverTooltip.classList.add('visible');
  epgHoverTooltip.setAttribute('aria-hidden', 'false');
  positionEpgHoverBesideTile(tile);
}
// WISI EPG hover reuses the passive channel tooltip. Load only on hover;
// the periodic /api/state payload keeps its compact no-event summaries.
function wisiEpgHoverHtml(data) {
  const text=wisiText;
  const channels=Array.isArray(data?.channels)?data.channels:[];
  const visible=channels.slice(0,4);
  const count=Math.max(0,Number(data?.channel_count)||channels.length);
  const programme=(event,label)=>{
    const title=event?.title||text('Нет программы','No programme',
      'Nema programa','Kein Programm');
    return '<div class="wisi-epg-hover-line"><span>'+label+'</span>'+
      escapeHtmlValue(event?.start_utc?formatEpgClock(event.start_utc)+' · ':'')+
      escapeHtmlValue(title)+'</div>';
  };
  const rows=visible.map(channel=>
    '<div class="wisi-epg-hover-channel"><strong>'+
    escapeHtmlValue(channel.name||'SID '+Number(channel.sid||0))+'</strong>'+
    programme(channel.now,text('Сейчас','Now','Sada','Jetzt'))+
    programme(channel.next,text('Далее','Next','Sljedeće','Danach'))+
    '</div>').join('');
  const remaining=Math.max(0,count-visible.length);
  return '<div class="epg-hover-heading">EPG · '+
    escapeHtmlValue(data?.name||'WISI EPG')+'</div>'+
    (rows||'<div class="wisi-epg-hover-channel">'+text(
      'Нет назначенных каналов','No assigned channels',
      'Nema dodijeljenih kanala','Keine zugewiesenen Kanäle')+'</div>')+
    (remaining?'<div class="wisi-epg-hover-extra">+'+remaining+' '+
      text('каналов','channels','kanala','Kanäle')+'</div>':'');
}
function wisiEpgHoverShowContent(tile, html) {
  if(epgHoverTile!==tile||!epgHoverTooltip)return;
  epgHoverTooltip.innerHTML=html;
  epgHoverTooltip.classList.add('wisi-epg-tooltip','visible');
  epgHoverTooltip.setAttribute('aria-hidden','false');
  positionEpgHoverBesideTile(tile);
}
async function showWisiEpgHover(tile,outputId) {
  if(!tile||!window.matchMedia('(hover:hover)').matches)return;
  hideEpgHover();
  const token=++wisiEpgHoverToken;
  if(!epgHoverTooltip){
    epgHoverTooltip=document.createElement('div');
    epgHoverTooltip.className='epg-hover-tooltip';
    epgHoverTooltip.setAttribute('aria-hidden','true');
    document.body.appendChild(epgHoverTooltip);
  }
  epgHoverTile=tile;
  const cached=wisiEpgHoverCache.get(outputId);
  if(cached&&Date.now()-cached.time<30000){
    wisiEpgHoverShowContent(tile,wisiEpgHoverHtml(cached.data));
    return;
  }
  wisiEpgHoverShowContent(tile,'<div class="epg-hover-heading">WISI EPG</div>'+
    '<div class="wisi-epg-hover-line">'+wisiText('Загрузка EPG…',
      'Loading EPG…','Učitavanje EPG-a…','EPG wird geladen…')+'</div>');
  try {
    const data=await fetchJson('/api/epg-udp/preview?output_id='+
      encodeURIComponent(String(outputId)),{cache:'no-store'},12000);
    wisiEpgHoverCache.set(outputId,{time:Date.now(),data});
    if(wisiEpgHoverCache.size>32)
      wisiEpgHoverCache.delete(wisiEpgHoverCache.keys().next().value);
    if(token!==wisiEpgHoverToken||epgHoverTile!==tile)return;
    wisiEpgHoverShowContent(tile,wisiEpgHoverHtml(data));
  } catch(error) {
    if(token!==wisiEpgHoverToken||epgHoverTile!==tile)return;
    wisiEpgHoverShowContent(tile,'<div class="epg-hover-heading">WISI EPG</div>'+
      '<div class="wisi-epg-hover-line">'+wisiText('EPG недоступен',
        'EPG unavailable','EPG nije dostupan','EPG nicht verfügbar')+'</div>');
  }
}
async function openEpgModal(id) {
  const stream = streamById(id);
  if (!stream) return;
  openModal(`
    <h2>EPG · ${escapeHtmlValue(stream.name || stream.id)}</h2>
    <div class="epg-empty">${uiBiText('Загрузка EPG…','Loading EPG…')}</div>
  `);
  document.getElementById('modalContent').classList.add('epg-modal');

  try {
    const data = await fetchJson(
      '/api/epg?stream_id=' + encodeURIComponent(String(id)),
      {cache:'no-store'});
    if (!data.enabled) {
      openModal(`
        <h2>EPG · ${escapeHtmlValue(stream.name || stream.id)}</h2>
        <div class="epg-empty">${uiBiText('EPG выключен для этого канала.','EPG is disabled for this channel.')}</div>
        <div class="modal-actions"><button class="button-secondary" onclick="closeModal()">${t('close')}</button></div>
      `);
      document.getElementById('modalContent').classList.add('epg-modal');
      return;
    }

    const events = Array.isArray(data.events) ? data.events : [];
    const currentId = Number(data.now?.event_id ?? -1);
    const currentStart = Number(data.now?.start_utc ?? -1);
    const rows = events.length ? events.map(event => {
      const start = Number(event.start_utc || 0);
      const end = Number(event.end_utc || 0);
      const current =
        Number(event.event_id ?? -2) === currentId &&
        start === currentStart;
      return `
        <div class="epg-event${current ? ' current' : ''}">
          <div class="epg-time">${formatEpgDate(start)}<br>${formatEpgClock(start)}–${formatEpgClock(end)}</div>
          <div>
            <div class="epg-title">${escapeHtmlValue(event.title || uiBiText('Без названия','Untitled'))}</div>
            ${event.description ? `<div class="epg-description">${escapeHtmlValue(event.description)}</div>` : ''}
          </div>
        </div>`;
    }).join('') : `<div class="epg-empty">${uiBiText('EIT ещё не получен.','EIT has not been received yet.')}</div>`;

    openModal(`
      <h2>EPG · ${escapeHtmlValue(stream.name || stream.id)}</h2>
      <div class="epg-headline">
        <span>SID ${Number(data.service_id || stream.input_service_id || 0)}</span>
        <span>·</span>
        <span>${Number(data.sections || 0)} EIT</span>
        <span>·</span>
        <span>${events.length} ${uiBiText('событий','events')}</span>
      </div>
      <div class="epg-list">${rows}</div>
      <div class="modal-actions"><button class="button-secondary" onclick="closeModal()">${t('close')}</button></div>
    `);
    document.getElementById('modalContent').classList.add('epg-modal');
  } catch (error) {
    openModal(`
      <h2>EPG · ${escapeHtmlValue(stream.name || stream.id)}</h2>
      <div class="epg-empty">${escapeHtmlValue(error?.message || String(error))}</div>
      <div class="modal-actions"><button class="button-secondary" onclick="closeModal()">${t('close')}</button></div>
    `);
    document.getElementById('modalContent').classList.add('epg-modal');
  }
}

function streamStoppingLabel() {
  return language === 'ru' ? 'Остановка...' :
    language === 'hr' ? 'Zaustavljanje...' : 'Stopping...';
}
function updateStreamTile(tile, stream) {
  if (!tile || !stream) return;
  tile.classList.toggle('active', !!stream.active);
  // Distinguish a running stream without outgoing packets from a healthy
  // green channel in the optional Astra-style dashboard.
  tile.classList.toggle('cesbo-no-output',
    !!stream.active && !stream.stop_pending &&
    !(Number(stream.bitrate_out_kbps)>0));

  const statusPill = tile.querySelector('[data-role="status-pill"]');
  if (statusPill) {
    statusPill.className = `status-pill ${stream.stop_pending ? 'stopped' : (stream.active ? 'active' : 'stopped')}`;
    statusPill.textContent = stream.stop_pending ? streamStoppingLabel() :
      (stream.active ? (stream.using_backup ? 'Backup' : 'Online') :
       ((stream.activation_mode || 'online') === 'ondemand' ? 'OnDemand' : 'Offline'));
  }
  const tileClock = tile.querySelector('[data-role="tile-uptime"]');
  if (tileClock) {
    const started = Number(stream.running_started_mono_ms || 0);
    const elapsed = Math.max(0, Number(stream.running_seconds || 0));
    const active = stream.active === true && started > 0 &&
      Number.isFinite(started) && Number.isFinite(elapsed);
    if (!active) {
      tileClock.classList.add('offline');
      tileClock.textContent = '—';
      tileClock.dataset.startedMonoMs = '';
      delete tileClock.dataset.elapsedBase;
      delete tileClock.dataset.elapsedSyncedAt;
    } else {
      tileClock.classList.remove('offline');
      const now = Date.now();
      const generation = String(started);
      const base = Number(tileClock.dataset.elapsedBase);
      const sample = Number(tileClock.dataset.elapsedSyncedAt);
      const projected = base + Math.max(0, (now - sample) / 1000);
      // Preserve a steady local clock between state polls. Re-anchor
      // immediately after a real tile restart or if polling was delayed.
      if (tileClock.dataset.startedMonoMs !== generation ||
          !Number.isFinite(base) || !Number.isFinite(sample) ||
          !tileClock.dataset.elapsedBase ||
          Math.abs(projected - elapsed) > 2) {
        tileClock.dataset.startedMonoMs = generation;
        tileClock.dataset.elapsedBase = String(elapsed);
        tileClock.dataset.elapsedSyncedAt = String(now);
        tileClock.textContent = formatElapsedSeconds(elapsed);
      }
    }
  }
  const runtimeStatus = tile.querySelector('[data-role="runtime-status"]');
  if (runtimeStatus) {
    const value = stream.stop_pending ? streamStoppingLabel() : tileRuntimeStatus(stream.status);
    const running = !stream.stop_pending && tileRuntimeStatusIsRunning(value);
    runtimeStatus.className = `runtime-status${running ? ' running-dot' : ''}`;
    runtimeStatus.textContent = running ? '' : value;
    runtimeStatus.title = value;
    runtimeStatus.setAttribute('aria-label', value);
  }

  if (stream.dvb_input) {
    const available = !!stream.dvb_signal_available;
    const locked = !!stream.dvb_locked;
    updateDvbMeter(tile, 'signal', stream.dvb_signal, available, locked, false);
    updateDvbMeter(tile, 'quality', stream.dvb_quality, available, locked, !!stream.dvb_quality_estimated);
    const tuneDetails = tile.querySelector('[data-role="dvb-tune-details"]');
    if (tuneDetails) tuneDetails.textContent = dvbTuneDetails(stream);
    const frontendDetails = tile.querySelector('[data-role="dvb-frontend-details"]');
    if (frontendDetails) frontendDetails.textContent = dvbFrontendDetails(stream);
  }

  const activeInput = tile.querySelector('[data-role="active-input"]');
  if (activeInput) {
    activeInput.textContent = `${stream.active_input_label || t('primary')} · ${stream.active_input_uri || stream.input_uri || '—'}`;
    activeInput.title = activeInput.textContent;
  }

  // Refresh an already visible hover without rebuilding the tile or moving focus.
  if (epgHoverTile === tile) showEpgHover(tile, stream);

  const bitrateIn = tile.querySelector('[data-role="bitrate-in"]');
  if (bitrateIn) bitrateIn.textContent = stream.bitrate_in_kbps ? `${stream.bitrate_in_kbps} kbps` : '—';

  const bitrateOut = tile.querySelector('[data-role="bitrate-out"]');
  if (bitrateOut) bitrateOut.textContent = stream.bitrate_out_kbps ? `${stream.bitrate_out_kbps} kbps` : '—';

  const caStatus = tile.querySelector('[data-role="ca-status"]');
  if (caStatus) caStatus.textContent = caStreamStatusText(stream);

  const decodeInfo = caDecodeInfo(stream);
  const decodePill = tile.querySelector('[data-role="decode-status"]');
  if (decodePill) {
    decodePill.className = `decode-pill ${decodeInfo.cls}`;
    decodePill.textContent = decodeInfo.text;
    decodePill.title = `${decodeInfo.detail}. Контроль по A/V PID, scrambling_control и валидному PES на выходе.`;
  }

  const compactStatus=tile.querySelector('[data-role="cesbo-compact-status"]');
  if(compactStatus){
    const active=!!stream.active;
    const kbps=Number(stream.bitrate_out_kbps)||0;
    const outputOk=active&&kbps>0;
    compactStatus.className='cesbo-compact-status'+
      (stream.stop_pending?' pending':outputOk?' online':active?' no-output':'');
    compactStatus.textContent=stream.stop_pending?streamStoppingLabel():
      !active?tileLayoutText('Неактивен','Inactive','Neaktivan','Inaktiv'):
      Math.max(0,Math.round(kbps))+' kbit/s';
    compactStatus.title=stream.using_backup
      ?tileLayoutText('Резервный источник','Backup source','Rezervni izvor','Reservequelle')
      :stream.active?tileLayoutText('Исходящий битрейт','Output bitrate','Izlazni bitrate','Ausgangsbitrate'):'';
  }
  const toggleButton = tile.querySelector('[data-role="stream-toggle"]');
  if (toggleButton) {
    toggleButton.className = stream.active ? 'stop-button' : 'start-button';
    toggleButton.textContent = stream.stop_pending
      ? (stream.stop_force_requested
          ? (language==='ru' ? 'Повторить отмену I/O' : language==='hr' ? 'Ponovi prekid I/O' : 'Repeat I/O abort')
          : (language==='ru' ? 'Принудительно остановить' : language==='hr' ? 'Prisilno zaustavi' : 'Force stop'))
      : (stream.active ? t('stop') : t('start'));
    toggleButton.disabled = false;
    toggleButton.dataset.streamId = String(stream.id);
    toggleButton.dataset.streamActive = stream.active ? '1' : '0';
    toggleButton.onclick = null;
  }
}
// V535 TILE SEARCH PURE LOGIC BEGIN
function normalizeTileSearch(text) {
  return String(text??'').trim().toLocaleLowerCase().replace(/\s+/g,' ');
}
function tileSearchIpv4Parts(text) {
  const parts=String(text||'').split('.');
  if(parts.length!==4||!parts.every(p=>/^\d{1,3}$/.test(p)&&Number(p)<=255))return null;
  return parts.map(Number);
}
function tileSearchHost(uri) {
  try {
    const raw=String(uri||'').trim();
    if(!raw)return '';
    const parsed=new URL(/^[a-z][a-z0-9+.-]*:\/\//i.test(raw)?raw:'udp://'+raw);
    return String(parsed.hostname||'').replace(/^\[|\]$/g,'').toLowerCase();
  }catch(_){return '';}
}
function tileSearchStreamFields(stream, interfaces=[]) {
  const fields=[
    stream.name,stream.id,stream.tvg_id,stream.service_name,stream.service_provider,
    stream.input_uri,stream.active_input_uri,stream.backup_input_uri,
    stream.input_interface_address,stream.interface_address,
    stream.input_interface_name,stream.interface_name,stream.device_name,
    stream.dvb_device_name,stream.dvb_nit_network_name,stream.dvb_nit_orbital_position,
    stream.dvb_card_key,stream.output_host,stream.output_port,stream.vlc_link
  ];
  if(stream.dvb_input===true){
    fields.push('adapter'+stream.dvb_adapter,'A'+stream.dvb_adapter,
      'frontend'+stream.dvb_frontend,
      '/dev/dvb/adapter'+stream.dvb_adapter+'/frontend'+stream.dvb_frontend);
  }
  // Read configured output links and domains, not only the primary output.
  for(const output of [...(Array.isArray(stream.outputs)?stream.outputs:[]),
                       ...(Array.isArray(stream.vlc_links)?stream.vlc_links:[])]) {
    if(!output||typeof output!=='object')continue;
    for(const key of ['url','output_host','output_port','interface_address','host','name',
                      'address','output_uri'])fields.push(output[key]);
  }
  const inputAddresses=[stream.input_interface_address,stream.interface_address];
  for(const iface of interfaces){
    if(!iface||typeof iface!=='object')continue;
    const address=String(iface.address||'');
    if(address && inputAddresses.some(a=>String(a||'')===address))
      fields.push(iface.name,iface.display_name,iface.device,iface.address);
  }
  return fields.filter(value=>value!==undefined&&value!==null).map(String);
}
function tileSearchMatchesStream(stream,query,interfaces=[]) {
  const needle=normalizeTileSearch(query);
  if(!needle)return true;
  const fields=tileSearchStreamFields(stream,interfaces);
  const text=normalizeTileSearch(fields.join(' '));
  if(needle.split(' ').every(term=>text.includes(term)))return true;
  // CIDR: compare numeric IPv4 prefixes against addresses in configured
  // primary/backup/active inputs and outputs (never guess via DNS lookup).
  const cidr=needle.match(/^(\d{1,3}(?:\.\d{1,3}){3})\/(\d{1,2})$/);
  if(!cidr)return false;
  const base=tileSearchIpv4Parts(cidr[1]),bits=Number(cidr[2]);
  if(!base||bits>32)return false;
  const mask=bits===0?0:(0xffffffff<<(32-bits))>>>0;
  const network=(base[0]*16777216+base[1]*65536+base[2]*256+base[3])>>>0;
  return fields.some(field=>{
    const host=tileSearchHost(field);
    const parts=tileSearchIpv4Parts(host);
    if(!parts)return false;
    const address=(parts[0]*16777216+parts[1]*65536+parts[2]*256+parts[3])>>>0;
    return (address&mask)===(network&mask);
  });
}
// V535 TILE SEARCH PURE LOGIC END

let tileSearchQuery='';
function setTileSearch(value) {
  tileSearchQuery=normalizeTileSearch(value).slice(0,256);
  applyTileSearch();
}
function clearTileSearch() {
  const input=document.getElementById('tileSearchInput');
  if(input)input.value='';
  tileSearchQuery='';
  applyTileSearch();
  if(input)input.focus();
}
function applyTileSearch() {
  const tiles=document.getElementById('tiles');
  const clear=document.getElementById('tileSearchClear');
  const empty=document.getElementById('tileSearchEmpty');
  if(clear)clear.hidden=!tileSearchQuery;
  if(!tiles)return;
  const filtering=!!tileSearchQuery;
  const byId=new Map((state.streams||[]).map(stream=>[String(stream.id),stream]));
  const interfaces=[...(state.interfaces||[]),...(state.input_interfaces||[])];
  let visible=0;
  for(const tile of tiles.querySelectorAll('.tile[data-stream-id]')) {
    const stream=byId.get(tile.dataset.streamId);
    const matched=!filtering || (!!stream &&
      (tileSearchMatchesStream(stream,tileSearchQuery,interfaces) ||
       (stream.dvb_input===true &&
        normalizeTileSearch(streamSatelliteTransponderInfo(stream)?.title).includes(tileSearchQuery)) ||
       (stream.dvb_input!==true &&
        normalizeTileSearch(streamInputNetworkGroup(stream).title).includes(tileSearchQuery))));
    tile.hidden=!matched;
    if(matched)++visible;
  }
  for(const details of tiles.querySelectorAll('.input-subgroup,.dvb-card-group')) {
    const groupTitle=details.querySelector(':scope > summary .input-subgroup-title, :scope > summary .dvb-card-title');
    const groupMatch=filtering&&normalizeTileSearch(groupTitle?.textContent).includes(tileSearchQuery);
    if(groupMatch){
      for(const tile of details.querySelectorAll('.tile[data-stream-id]')){
        if(tile.hidden){tile.hidden=false;++visible;}
      }
    }
    const hasMatches=!!details.querySelector('.tile[data-stream-id]:not([hidden])');
    details.hidden=filtering&&!hasMatches;
    if(filtering&&hasMatches)details.open=true;
    else if(!filtering){
      if(details.classList.contains('input-subgroup'))
        details.open=inputSubgroupOpen[details.dataset.subgroupKey]!==false;
      else details.open=dvbCardGroupOpen[details.dataset.cardKey]===true;
    }
  }
  for(const section of tiles.querySelectorAll('.non-dvb-tile-group:not(.wisi-epg-group)'))
    section.hidden=filtering&&!section.querySelector('.tile[data-stream-id]:not([hidden])');
  for(const epgTile of tiles.querySelectorAll('.wisi-epg-tile')){
    const text=[epgTile.dataset.wisiOutputName,epgTile.dataset.wisiOutputId,
      epgTile.dataset.wisiOutputEndpoint,epgTile.dataset.wisiOutputMode,
      'wisi epg xmltv eit pid 18'].join(' ');
    const matched=!filtering||normalizeTileSearch(text).includes(tileSearchQuery);
    epgTile.hidden=!matched;
    if(matched)++visible;
  }
  for(const group of tiles.querySelectorAll('.wisi-epg-group')){
    const hasMatches=!!group.querySelector('.wisi-epg-tile:not([hidden])');
    group.hidden=filtering&&!hasMatches;
    if(filtering&&hasMatches)group.open=true;
    else if(!filtering)group.open=inputSubgroupOpen['wisi-epg']!==false;
  }
  if(empty){
    empty.hidden=!filtering||visible>0;
    if(!empty.hidden)empty.textContent=language==='ru'?'Каналы не найдены':
      language==='hr'?'Nema pronađenih kanala':language==='de'?'Keine passenden Kanäle':'No matching channels';
  }
}

function updateLiveTiles() {
  const headerServerName = document.getElementById('headerServerName');
  const totalCount = document.getElementById('totalCount');
  const activeCount = document.getElementById('activeCount');
  if (headerServerName) headerServerName.textContent = state.server_name || 'DVBStreamer5';
  if (totalCount) totalCount.textContent = state.stream_count ?? (state.streams || []).length;
  if (activeCount) activeCount.textContent = state.active_count ?? (state.streams || []).filter(stream => stream.active).length;
  const tiles = document.getElementById('tiles');
  if (!tiles) return;
  const tileElements = Array.from(tiles.querySelectorAll('.tile[data-stream-id]'));
  const byId = new Map(tileElements.map(tile => [tile.dataset.streamId, tile]));
  (state.streams || []).forEach(stream => updateStreamTile(byId.get(String(stream.id)), stream));
  updateDvbCardGroupCounts(tiles);
  updateInputSubgroupCounts(tiles);
  applyTileSearch();
}
// These controls act on WISI EIT UDP outputs, never media stream actions.
const wisiEpgPendingActions = new Set();
async function wisiEpgTileAction(outputId, action, autoStart=null, control=null) {
  if (wisiEpgPendingActions.has(outputId)) return;
  wisiEpgPendingActions.add(outputId);
  if(control) control.disabled=true;
  try {
    const result=await fetchJson('/api/epg-udp/action',{
      method:'POST',headers:{'Content-Type':'application/json'},
      body:JSON.stringify({id:outputId,action,auto_start:autoStart})
    });
    if(result.result!=='ok') throw Error(result.error||'WISI EPG action failed');
    if(Array.isArray(result.status?.outputs)){
      wisiEpgUdpOutputs=result.status.outputs;
      state.epg_udp_outputs=wisiEpgSummary(wisiEpgUdpOutputs);
    }
    render(true);
  } catch(error) {
    if(action==='autostart'&&control)control.checked=!autoStart;
    uiError(error?.message||error);
  } finally {
    wisiEpgPendingActions.delete(outputId);
    if(control)control.disabled=false;
  }
}

// V589: one-action paste (no modal, no confirmation); stopped by the backend.
let tileClipboardFallback = '';
let tileClipboardMenu = null;
let tileClipboardApplying = false;
function tileClipboardText(ru,en,hr,de){return wisiText(ru,en,hr,de);}
function closeTileClipboardMenu(){
  if(tileClipboardMenu){tileClipboardMenu.remove();tileClipboardMenu=null;}
}
function openTileClipboardMenu(event,kind,id){
  closeTileClipboardMenu();
  hideEpgHover();
  const menu=document.createElement('div');
  menu.className='tile-clipboard-menu';
  menu.setAttribute('role','menu');
  const add=(label,handler)=>{
    const button=document.createElement('button');
    button.type='button';
    button.setAttribute('role','menuitem');
    button.textContent=label;
    button.addEventListener('click',()=>{closeTileClipboardMenu();void handler();});
    menu.appendChild(button);
  };
  if(kind&&id)add(tileClipboardText('Копировать плитку','Copy tile',
    'Kopiraj pločicu','Kachel kopieren'),
    ()=>copyTileClipboard(kind,id));
  add(tileClipboardText('Вставить плитку','Paste tile',
    'Zalijepi pločicu','Kachel einfügen'),
    ()=>pasteTileClipboardFromMenu());
  document.body.appendChild(menu);
  const width=menu.offsetWidth,height=menu.offsetHeight;
  menu.style.left=Math.max(8,Math.min(event.clientX,innerWidth-width-8))+'px';
  menu.style.top=Math.max(8,Math.min(event.clientY,innerHeight-height-8))+'px';
  tileClipboardMenu=menu;
  menu.querySelector('button')?.focus();
}
// Other WISI tile-control tests evaluate this section without a real DOM.
if(typeof document!=='undefined'){
  document.addEventListener('contextmenu',event=>{
    const area=document.getElementById('tiles');
    const mptsList=event.target.closest?.('.mpts-list');
    if((!area||!area.contains(event.target))&&!mptsList)return;
    if(event.target.closest?.('input,textarea,select,button,a,[contenteditable]'))return;
    const tile=event.target.closest?.(
      '.tile[data-stream-id],.tile[data-wisi-output-id],.mpts-row[data-mpts-output-id]');
    const kind=tile?.dataset.streamId?'stream':
      tile?.dataset.wisiOutputId?'wisi_epg':
      tile?.dataset.mptsOutputId?'mpts':'';
    const id=tile?.dataset.streamId||tile?.dataset.wisiOutputId||
      tile?.dataset.mptsOutputId||'';
    event.preventDefault();
    openTileClipboardMenu(event,kind,id);
  });
  document.addEventListener('click',event=>{
    if(tileClipboardMenu&&!tileClipboardMenu.contains(event.target))closeTileClipboardMenu();
  });
  document.addEventListener('keydown',event=>{
    if(event.key==='Escape')closeTileClipboardMenu();
  });
  // HTTP panels are insecure contexts: the browser forbids clipboard.readText().
  // Native Ctrl+V still exposes clipboardData through this trusted paste event.
  // Accept only our versioned tile schema; leave ordinary text pasting alone.
  document.addEventListener('paste',event=>{
    if(event.target.closest?.('input,textarea,select,[contenteditable]'))return;
    const raw=event.clipboardData?.getData('text/plain')||'';
    if(!tileClipboardRecognized(raw))return;
    event.preventDefault();
    void pasteTileClipboardDirect(raw);
  });
}
function tileClipboardRecognized(raw){
  if(typeof raw!=='string'||raw.length>128*1024||!raw.trim().startsWith('{'))
    return false;
  try{
    const item=JSON.parse(raw);
    return item?.schema==='DVBStreamer5/tile' &&
      item?.format_version===1 &&
      ['stream','wisi_epg','mpts'].includes(item?.kind) &&
      item.tile&&typeof item.tile==='object'&&!Array.isArray(item.tile);
  }catch(_){return false;}
}
async function copyTileClipboard(kind,id){
  try{
    const data=await fetchJson('/api/tile-clipboard/export?kind='+
      encodeURIComponent(kind)+'&id='+encodeURIComponent(id),{cache:'no-store'});
    if(data.result!=='ok'||data.schema!=='DVBStreamer5/tile')
      throw Error(data.error||'Invalid tile export');
    const item={schema:data.schema,format_version:data.format_version,
      kind:data.kind,tile:data.tile,warnings:data.warnings||[]};
    const contents=JSON.stringify(item,null,2);
    if(contents.length>128*1024)throw Error('Tile is too large');
    tileClipboardFallback=contents;
    let copied=false;
    if(navigator.clipboard?.writeText&&window.isSecureContext){
      try{await navigator.clipboard.writeText(contents);copied=true;}catch(_){}
    }
    if(!copied)try{copied=fallbackCopyText(contents);}catch(_){}
    if(!copied){
      throw Error(tileClipboardText(
        'Не удалось скопировать. Откройте панель по HTTPS и повторите.',
        'Could not copy. Open the panel over HTTPS and retry.',
        'Kopiranje nije uspjelo. Otvorite ploču putem HTTPS-a i pokušajte ponovno.',
        'Kopieren fehlgeschlagen. Panel über HTTPS öffnen und erneut versuchen.'));
    }
    tileClipboardNotice(tileClipboardText('Настройки плитки скопированы',
      'Tile settings copied','Postavke pločice kopirane',
      'Kacheleinstellungen kopiert'));
  }catch(error){uiError(error?.message||error);}
}
function tileClipboardNotice(message){
  const toast=document.createElement('div');
  toast.textContent=message;
  toast.style.cssText='position:fixed;right:18px;bottom:18px;z-index:100091;'+
    'padding:10px 14px;background:#183b31;color:#bfffe3;border:1px solid #3a9b74;border-radius:9px';
  document.body.appendChild(toast);
  window.setTimeout(()=>toast.remove(),3500);
}
async function pasteTileClipboardFromMenu(){
  // A single click in a secure browser context reads the system clipboard and
  // imports the new tile immediately, without preview dialogs.
  let raw='';
  if(navigator.clipboard?.readText&&window.isSecureContext){
    try{raw=await navigator.clipboard.readText();}catch(_){}
  }
  // An in-page copy/paste can use the fallback without readText permission.
  if(!tileClipboardRecognized(raw)&&tileClipboardRecognized(tileClipboardFallback))
    raw=tileClipboardFallback;
  if(tileClipboardRecognized(raw)){
    await pasteTileClipboardDirect(raw);
    return;
  }
  tileClipboardNotice(tileClipboardText(
    'Нажмите Ctrl+V на панели — плитка вставится сразу',
    'Press Ctrl+V in the panel to paste the tile immediately',
    'Pritisnite Ctrl+V na ploči za trenutno lijepljenje pločice',
    'Strg+V im Panel drücken, um die Kachel sofort einzufügen'));
}
async function pasteTileClipboardDirect(raw){
  if(tileClipboardApplying)return;
  if(!tileClipboardRecognized(raw)){
    uiError(tileClipboardText(
      'Буфер не содержит плитку DVBStreamer5','Clipboard does not contain a DVBStreamer5 tile',
      'Međuspremnik ne sadrži DVBStreamer5 pločicu',
      'Zwischenablage enthält keine DVBStreamer5-Kachel'));
    return;
  }
  tileClipboardApplying=true;
  try{
    const item=JSON.parse(raw);
    const response=await fetchJson('/api/tile-clipboard/paste',{
      method:'POST',headers:{'Content-Type':'application/json'},
      body:JSON.stringify({action:'apply',item})
    });
    if(response.result!=='ok'||!response.applied)
      throw Error(response.error||'Paste failed');
    await fetchState();
    if(item.kind==='mpts'&&document.getElementById('modalContent')?.classList.contains('mpts-modal')){
      await fetchMptsStatus();
      renderMptsList();
    }
    const message=tileClipboardText(
      'Плитка вставлена и выключена. Настройте её перед запуском.',
      'Tile pasted and stopped. Configure it before starting.',
      'Pločica je zalijepljena i zaustavljena. Podesite je prije pokretanja.',
      'Kachel eingefügt und gestoppt. Vor dem Start konfigurieren.');
    tileClipboardNotice(message);
    const warnings=Array.isArray(response.warnings)?response.warnings:[];
    if(warnings.some(w=>/no matching|unavailable|reassign/i.test(w))){
      uiError(tileClipboardText(
        'Некоторые привязки не найдены на этом сервере — исправьте их в редакторе.',
        'Some references are unavailable on this server; reassign them in the editor.',
        'Neke veze nisu dostupne na ovom poslužitelju; prilagodite ih u uređivaču.',
        'Einige Zuordnungen fehlen auf diesem Server; im Editor neu zuweisen.'));
    }
  }catch(error){uiError(error?.message||error);}
  finally{tileClipboardApplying=false;}
}

function renderWisiEpgTiles(tiles) {
  const outputs=Array.isArray(state.epg_udp_outputs)?state.epg_udp_outputs:[];
  if(!outputs.length)return;
  const text=wisiText;
  const group=document.createElement('details');
  group.className='non-dvb-tile-group wisi-epg-group';
  group.dataset.subgroupKey='wisi-epg';
  group.open=inputSubgroupOpen['wisi-epg']!==false;
  const summary=document.createElement('summary');
  const heading=document.createElement('strong');
  heading.className='wisi-epg-title';
  heading.textContent='WISI EPG';
  const arrow=document.createElement('span');
  arrow.className='wisi-epg-spoiler-space';
  arrow.setAttribute('aria-hidden','true');
  const count=document.createElement('span');
  count.className='wisi-epg-count';
  count.textContent=outputs.filter(o=>o&&o.enabled&&Number(o.channel_count)>0).length+'/'+
    outputs.length;
  count.title=text('Активных EPG-выходов','Active EPG outputs',
    'Aktivni EPG izlazi','Aktive EPG-Ausgänge');
  summary.append(heading,arrow,count);
  group.appendChild(summary);
  group.addEventListener('toggle',()=>{
    if(tileSearchQuery)return;
    rememberInputSubgroup('wisi-epg',group.open);
  });
  const grid=document.createElement('div');
  grid.className='tile-grid wisi-epg-tiles';
  group.appendChild(grid);
  tiles.appendChild(group);
  for(const out of outputs){
    if(!out||!out.id)continue;
    const tile=document.createElement('div');
    const channels=Math.max(0,Number(out.channel_count)||0);
    const running=!!out.enabled;
    const active=running&&channels>0;
    tile.className='tile wisi-epg-tile'+(active?' active':'');
    tile.dataset.wisiOutputId=String(out.id);
    tile.dataset.wisiOutputName=String(out.name||out.id);
    tile.dataset.wisiOutputEndpoint=String(out.output_host||'')+':'+Number(out.output_port||0);
    tile.dataset.wisiOutputMode=String(out.mode||'actual');
    const status=!running?text('Остановлено','Stopped','Zaustavljeno','Gestoppt'):
      !channels?text('Ожидание каналов','Awaiting channels','Čeka kanale','Wartet auf Kanäle'):
      text('Запущено','Running','Pokrenuto','Gestartet');
    tile.innerHTML=
      '<div class="top"><div class="tile-heading"><div class="title">'+
      escapeHtmlValue(out.name||out.id)+'</div>'+
      '<div class="status-line"><div class="status-pill '+(active?'active':'stopped')+'">'+
      status+'</div></div></div></div>'+
      '<div class="tile-actions"><div class="badge">WISI EPG · PID 18</div></div>'+
      '<div class="info">'+
      '<div class="info-row"><strong>UDP</strong><span>'+
      escapeHtmlValue(out.output_host||'')+':'+Number(out.output_port||0)+'</span></div>'+
      '<div class="info-row"><strong>'+text('Таблицы','Tables','Tablice','Tabellen')+
      '</strong><span>'+escapeHtmlValue((out.mode||'actual')==='barker'?'Barker / Other':'Actual')+'</span></div>'+
      '<div class="info-row"><strong>'+text('Интерфейс','Interface','Sučelje','Schnittstelle')+
      '</strong><span>'+escapeHtmlValue(out.interface_address||'Auto')+'</span></div>'+
      '<div class="info-row"><strong>'+text('Каналов EPG','EPG channels','EPG kanali','EPG-Kanäle')+
      '</strong><span>'+channels+'</span></div>'+
      '<div class="info-row"><strong>'+text('Битрейт CBR','CBR bitrate','CBR brzina','CBR-Bitrate')+
      '</strong><span>'+Number(out.bitrate_kbps||3000)+' kbps</span></div>'+
      '</div><div class="cesbo-compact-status">'+
      (active?Number(out.bitrate_kbps||3000)+' kbit/s':status)+'</div>'+
      '<button type="button" class="cesbo-menu-trigger wisi-menu-trigger" data-cesbo-menu-toggle aria-haspopup="menu" aria-expanded="false" aria-label="'+
      text('Действия с EPG-выходом','EPG output actions','Radnje EPG izlaza','EPG-Ausgangsaktionen')+'">⋯</button>'+
      '<div class="controls">'+
      '<button type="button" data-wisi-toggle class="'+(running?'stop-button':'start-button')+'">'+
      (running?text('Стоп','Stop','Zaustavi','Stopp'):text('Старт','Start','Pokreni','Start'))+'</button>'+
      '<button type="button" data-wisi-edit>'+
      text('Ред.','Edit','Uredi','Bearb.')+'</button>'+
      '<label class="wisi-epg-auto-start"><input type="checkbox" data-wisi-auto-start '+
      (out.auto_start?'checked':'')+'>'+
      text('Автостарт','Autostart','Automatsko pokretanje','Autostart')+
      '</label></div>';
    tile.querySelector('[data-wisi-toggle]').addEventListener('click',event=>{
      void wisiEpgTileAction(String(out.id),running?'stop':'start',null,event.currentTarget);
    });
    tile.querySelector('[data-wisi-auto-start]').addEventListener('change',event=>{
      void wisiEpgTileAction(String(out.id),'autostart',event.currentTarget.checked,event.currentTarget);
    });
    tile.querySelector('[data-wisi-edit]').addEventListener('click',()=>{
      void wisiEpgOpenTileEditor(String(out.id));
    });
    tile.addEventListener('mouseenter',()=>{
      void showWisiEpgHover(tile,String(out.id));
    });
    tile.addEventListener('mouseleave',hideEpgHover);
    grid.appendChild(tile);
  }
}
function render(force=false) {
  const tiles = document.getElementById('tiles');
  if (!tiles) return;
  tiles.classList.toggle('tiles-cesbo',tileLayoutMode==='cesbo');

  const signature = tilesStructureSignature();
  const streams = state.streams || [];
  if (!force && signature === lastTileStructureSignature &&
      tiles.querySelectorAll('.tile[data-stream-id]').length === streams.length) {
    updateLiveTiles();
    return;
  }

  hideEpgHover();
  closeCesboTileMenu();
  tiles.innerHTML = '';
  const grouped = makeDvbCardGroups(streams);
  const hasDvbCards = grouped.cards.length > 0;
  // A network-only installation must also get subnet groups.
  tiles.classList.toggle('grouped-tiles', streams.length > 0);
  const parents = new Map();
  const orderedStreams = [];
  for (const group of grouped.cards) {
    const buckets=makeSatelliteTransponderGroups(group.streams);
    // Satellite transponders are first-level groups, not children of a DVB card.
    // Preserve the physical card identity in each subgroup's key and TP label.
    for(const tp of buckets.transponders)
      addInputSubgroup(tiles,'tp:'+group.key+':'+tp.key,
        tp.title,tp.streams,parents,orderedStreams);
    if(!buckets.terrestrial.length)continue;
    const terrestrialGroups=makeTerrestrialMultiplexGroups(buckets.terrestrial);

    // V603: no adapter-level spoiler around terrestrial multiplexes.
    // DVB-T/T2 uses precisely the same single top-level, editable spoiler
    // (title / centered arrow / signal meters) as DVB-S/S2.
    for(const mux of terrestrialGroups.multiplexes){
      addInputSubgroup(tiles,'tt:'+group.key+':'+mux.key,
        mux.title,mux.streams,parents,orderedStreams);
    }
    // Preserve malformed/legacy terrestrial tiles even if no MUX can be
    // parsed safely. Do not invent tuning data or an editable MUX for them.
    if(terrestrialGroups.other.length){
      const grid=document.createElement('div');
      grid.className='tile-grid dvb-unconfigured-tiles';
      tiles.appendChild(grid);
      for(const stream of terrestrialGroups.other){
        parents.set(String(stream.id),grid);
        orderedStreams.push(stream);
      }
    }
  }
  if(grouped.network.length) {
    // No IP subnet spoilers: all network tiles share one visible grid.
    const section=document.createElement('section');
    section.className='non-dvb-tile-group';
    const heading=document.createElement('h2');
    heading.className='non-dvb-tile-heading';
    heading.textContent=t('networkStreams')+' ('+grouped.network.length+')';
    const grid=document.createElement('div');
    grid.className='tile-grid network-input-tiles';
    section.append(heading,grid);
    tiles.appendChild(section);
    for(const stream of sortNetworkInputStreams(grouped.network)) {
      parents.set(String(stream.id),grid);
      orderedStreams.push(stream);
    }
  }
  orderedStreams.forEach(stream => {
    const outputs = outputConfigsForStream(stream);
    const outputType = normalizedOutputType(outputs[0] || stream);
    const bitrateMode = streamBitrateMode(stream);
    const links = streamLinks(stream);
    const primaryLink = links[0]?.url || stream.vlc_link || `${stream.output_host || ''}:${stream.output_port || ''}`;
    const tile = document.createElement('div');
    tile.className = 'tile' + (stream.active ? ' active' : '');
    tile.dataset.streamId = String(stream.id);
    tile.dataset.streamName = String(stream.name || stream.id);
    // Avoid the native browser title covering our read-only EPG popup.
    tile.title = stream.epg_enabled === true ? '' : uiBiText('Двойной клик — предпросмотр','Double-click for preview');
    if (stream.epg_enabled === true) {
      tile.addEventListener('mouseenter', () => showEpgHover(tile));
      tile.addEventListener('mouseleave', hideEpgHover);
    }
    tile.innerHTML = `
      <div class="top">
        <div class="tile-heading">
          <div class="title" title="${escapeHtmlValue(stream.name || stream.id)}">${escapeHtmlValue(stream.name || stream.id)}</div>
          <div class="status-line">
            <div data-role="status-pill" class="status-pill ${stream.active ? 'active' : 'stopped'}">${stream.active ? (stream.using_backup ? 'Backup' : 'Online') : 'Offline'}</div>
            <span data-role="tile-uptime" class="tile-uptime elapsed-clock${stream.active ? '' : ' offline'}"
                  title="${subtitleUiTriText('Время с запуска канала', 'Time since channel start', 'Vrijeme od pokretanja kanala')}"
                  aria-label="${subtitleUiTriText('Время с запуска канала', 'Time since channel start', 'Vrijeme od pokretanja kanala')}">—</span>
            <span data-role="runtime-status" class="runtime-status${tileRuntimeStatusIsRunning(stream.status) ? ' running-dot' : ''}" title="${escapeHtmlValue(tileRuntimeStatus(stream.status))}" aria-label="${escapeHtmlValue(tileRuntimeStatus(stream.status))}">${tileRuntimeStatusIsRunning(stream.status) ? '' : escapeHtmlValue(tileRuntimeStatus(stream.status))}</span>
          </div>
        </div>
      </div>
      <div class="cesbo-compact-status" data-role="cesbo-compact-status"></div>
      <div class="tile-actions">
        <div class="badge">${outputs.length > 1 ? outputBadgeText(stream) : bitrateMode}</div>
        <button class="delete-button" title="${t('delete')}" aria-label="${t('delete')}" data-stream-action="delete" data-stream-id="${escapeHtmlValue(stream.id)}">×</button>
        <button type="button" class="cesbo-menu-trigger" data-cesbo-menu-toggle aria-haspopup="menu" aria-expanded="false" title="${tileLayoutText('Действия с каналом','Channel actions','Radnje kanala','Kanalaktionen')}" aria-label="${tileLayoutText('Действия с каналом','Channel actions','Radnje kanala','Kanalaktionen')}">⋯</button>
      </div>
      <div class="dvb-meters${stream.dvb_input ? '' : ' placeholder'}" title="${stream.dvb_input ? 'DVB Signal / Quality' : ''}">
        <div class="dvb-meter"><span data-role="dvb-signal-fill" class="dvb-meter-fill"></span><b data-role="dvb-signal-label" class="dvb-meter-label">S —</b></div>
        <div class="dvb-meter"><span data-role="dvb-quality-fill" class="dvb-meter-fill"></span><b data-role="dvb-quality-label" class="dvb-meter-label">Q —</b></div>
      </div>
      <div class="info">
        <div class="info-row"><strong>${t('output')}</strong><span title="${escapeHtmlValue((outputs.length > 1 ? outputBadgeText(stream) : outputType.toUpperCase()) + ' · ' + primaryLink)}">${escapeHtmlValue(outputs.length > 1 ? outputBadgeText(stream) : outputType.toUpperCase())} · ${escapeHtmlValue(primaryLink)}</span></div>
        <div class="info-row"><strong>${t('activeInput')}</strong><span data-role="active-input" title="${escapeHtmlValue((stream.active_input_label || t('primary')) + ' · ' + (stream.active_input_uri || stream.input_uri || '—'))}">${escapeHtmlValue(stream.active_input_label || t('primary'))} · ${escapeHtmlValue(stream.active_input_uri || stream.input_uri || '—')}</span></div>
        <div class="info-row"><strong>${t('primary')}</strong><span title="${escapeHtmlValue(stream.input_uri || '—')}">${escapeHtmlValue(stream.input_uri || '—')}</span></div>
        <div class="info-row"><strong>${t('backup')}</strong><span title="${escapeHtmlValue((stream.backup_input_uri || '—') + (stream.backup_input_type === 'file' && stream.backup_file_loop ? ' · loop' : ''))}">${escapeHtmlValue(stream.backup_input_uri || '—')}${stream.backup_input_type === 'file' && stream.backup_file_loop ? ' · loop' : ''}</span></div>
        <div class="info-row"><strong>${t('sid')}</strong><span>${stream.service_id || '—'}</span></div>
        ${stream.dvb_input ? `<div class="info-row"><strong>Frontend</strong><span data-role="dvb-frontend-details">${escapeHtmlValue(dvbFrontendDetails(stream))}</span></div>
        <div class="info-row"><strong>DVB tuning</strong><span data-role="dvb-tune-details">${escapeHtmlValue(dvbTuneDetails(stream))}</span></div>` : ''}
        ${(stream.conditional_access_client || stream.ci_plus_input || (Number.isInteger(stream.hardware_ci_device)&&stream.hardware_ci_device>=0)) ? `<div class="info-row"><strong>CA</strong><span data-role="ca-status">${caStreamStatusText(stream)}</span></div>
        <div class="info-row decode-row"><strong>Декодирование</strong><span data-role="decode-status" class="decode-pill ${caDecodeInfo(stream).cls}" title="Контроль по A/V PID, scrambling_control и валидному PES">${caDecodeInfo(stream).text}</span></div>` : `<div class="info-row placeholder"><strong>CA</strong><span>—</span></div>
        <div class="info-row placeholder decode-row"><strong>Декодирование</strong><span>—</span></div>`}
        <div class="info-row"><strong>${t('bitrateIn')}</strong><span data-role="bitrate-in">${stream.bitrate_in_kbps ? stream.bitrate_in_kbps + ' kbps' : '—'}</span></div>
        <div class="info-row"><strong>${bitrateMode === 'CBR' ? t('bitrateOut') : t('vbrOut')}</strong><span data-role="bitrate-out">${stream.bitrate_out_kbps ? stream.bitrate_out_kbps + ' kbps' : '—'}</span></div>
      </div>
      <div class="controls">
        <button data-role="stream-toggle" data-stream-action="toggle" data-stream-id="${escapeHtmlValue(stream.id)}" data-stream-active="${stream.active ? '1' : '0'}" class="${stream.active ? 'stop-button' : 'start-button'}">${stream.active ? t('stop') : t('start')}</button>
        <button data-stream-action="edit" data-stream-id="${escapeHtmlValue(stream.id)}">${t('edit')}</button>
        <button class="quality-button" data-stream-action="quality" data-stream-id="${escapeHtmlValue(stream.id)}">${t('chart')}</button>
        <button class="copy-button" data-stream-action="copy" data-stream-id="${escapeHtmlValue(stream.id)}">${links.length > 1 ? 'URLs' : 'URL'}</button>
      </div>`;
    (parents.get(String(stream.id)) || tiles).appendChild(tile);
    updateStreamTile(tile, stream);
    applyTileVisibility(tile);
  });
  renderWisiEpgTiles(tiles);
  lastTileStructureSignature = signature;
  updateLiveTiles();
}
async function toggleStream(id, active, button=null, force=false) {
  const stream = streamById(id);
  const body = active ? {id,force} : stream;
  if (!body) {
    uiError(`Stream not found in UI state: ${id}`);
    fetchState();
    return;
  }
  if (streamActionBusy.has(id)) return;
  streamActionBusy.add(id);
  const url = active ? '/api/stop-stream' : '/api/start-stream';
  const originalText = button?.textContent;
  if (button) {
    button.disabled = true;
    button.textContent = active ? 'Stopping...' : 'Starting...';
    setStreamStatusMessage(id, active ? 'Stopping stream...' : 'Starting stream...', 'pending');
  }
  const restoreTimer = setTimeout(() => {
    streamActionBusy.delete(id);
    restoreStreamButton(button, originalText);
    setStreamStatusMessage(id, active ? 'Stop request timed out' : 'Start request timed out', 'error');
  }, active ? 17000 : 47000);
  try {
    const data = await fetchJson(url, {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(body)}, active ? 15000 : 45000);
    if (data.result === 'error') throw new Error(data.error || (active ? 'Stop failed' : 'Start failed'));
    if (active && !force && !data.already_stopped) {
      // Automatic escalation if this exact generation has not stopped.
      setTimeout(() => {
        const latest = streamById(id);
        // The runtime generation may already have been detached from the
        // active map while its thread remains blocked in teardown. The
        // server-side stop_pending flag is authoritative for escalation.
        if (!latest?.stop_pending || latest.stop_force_requested ||
            streamActionBusy.has(id)) return;
        toggleStream(id, true, null, true);
      }, 9000);
    }
    if (active) {
      if (data.already_stopped) {
        markStreamStoppedInUi(id, 'stopped');
      } else {
        // A queued Stop is not a completed Stop: keep runtime uptime intact
        // until the server reports that the underlying generation is gone.
        const current = streamById(id);
        if (current) current.stop_pending = true;
        render(false);
      }
    }
    setStreamStatusMessage(id, active ?
      (data.already_stopped ? 'Stopped' : (force
        ? 'Force cancel signalled; waiting for safe teardown'
        : 'Stop queued; waiting for completion')) :
      'Start command accepted', active && !data.already_stopped ? 'pending' : 'ok');
  } catch (error) {
    const message = error?.message || String(error);
    if (active && message.includes('stream is not active')) {
      markStreamStoppedInUi(id, 'stopped');
      setStreamStatusMessage(id, 'Already stopped', 'ok');
    } else {
      setStreamStatusMessage(id, message, 'error');
      uiError(message);
    }
  } finally {
    clearTimeout(restoreTimer);
    streamActionBusy.delete(id);
    restoreStreamButton(button, originalText);
    setTimeout(fetchState, 300);
    setTimeout(fetchState, 1500);
  }
}
function deleteStream(id) {
  const stream = state.streams.find(s=>s.id===id);
  if (!stream || !window.confirm(`${t('removeConfirm')} «${stream.name || stream.id}»?`)) return;
  allowEmptyStreamStateOnce = state.streams.length === 1;
  fetch('/api/delete-stream', {method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id})})
    .then(()=>{
      lastKnownStreams = state.streams.filter(item => item.id !== id);
      closeModal();
      setTimeout(fetchState, 300);
    })
    .catch(error => {
      allowEmptyStreamStateOnce = false;
      uiError(error?.message || error);
    });
}
let latestVerifiedUpdate=null;
let updateRequestBusy=false;
function releaseText(ru,en,hr,de){return language==='ru'?ru:language==='hr'?hr:language==='de'?(de||en):en;}
let updateProgressDismissed=false;
function closeBinaryUpdateProgress(){
  updateProgressDismissed=true;
  const surface=document.getElementById('binaryUpdateProgress');
  if(surface)surface.hidden=true;
}
function updateProgress(phase,detail=''){
  const surface=document.getElementById('binaryUpdateProgress');
  const text=document.getElementById('binaryUpdateProgressText');
  if(!surface||!text)return;
  if(!updateProgressDismissed)surface.hidden=false;
  surface.dataset.phase=phase;
  const captions={
    checking:releaseText('Проверка версии на сайте…','Checking website release…','Provjera verzije na stranici…','Prüfe verfügbare Version…'),
    available:releaseText('Доступно обновление','Update available','Dostupno ažuriranje','Update verfügbar'),
    current:releaseText('Установлена актуальная версия','Already up to date','Verzija je ažurna','Bereits aktuell'),
    downloading:releaseText('Загрузка бинарного архива…','Downloading binary archive…','Preuzimanje binarne arhive…','Lade Programmarchiv herunter…'),
    verifying:releaseText('Проверка архива…','Checking archive integrity…','Provjera arhive…','Prüfe Archiv…'),
    installing:releaseText('Установка и перезапуск службы…','Installing and restarting service…','Instalacija i ponovno pokretanje servisa…','Installiere und starte Dienst neu…'),
    done:releaseText('Обновление завершено','Update completed','Ažuriranje završeno','Update abgeschlossen'),
    error:releaseText('Ошибка обновления','Update failed','Ažuriranje nije uspjelo','Update fehlgeschlagen'),
    starting:releaseText('Запуск обновления…','Starting update…','Pokretanje ažuriranja…','Starte Update…')
  };
  text.textContent=(captions[phase]||captions.starting)+(detail?' — '+detail:'');
}
function setUpdateButtonBusy(button,busy){
  if(!button)return;
  button.disabled=busy;
  button.classList.toggle('update-action-busy',busy);
}
async function checkBinaryUpdates(){
  if(updateRequestBusy)return;
  updateRequestBusy=true;
  const button=document.getElementById('checkReleaseButton');
  const installButton=document.getElementById('installReleaseButton');
  setUpdateButtonBusy(button,true);
  updateProgressDismissed=false;
  updateProgress('checking');
  latestVerifiedUpdate=null;
  if(installButton){installButton.hidden=true;installButton.style.display='none';}
  try{
    const response=await fetch('/api/update/check',{cache:'no-store',credentials:'same-origin'});
    const data=await response.json();
    if(!response.ok||data.result!=='ok')throw Error(data.error||'Release check failed');
    latestVerifiedUpdate=data.latest;
    if(installButton){
      installButton.hidden=false;
      installButton.style.display='';
      installButton.textContent=releaseText(
        'Обновить / новая копия','Update / new copy',
        'Ažuriraj / nova kopija','Aktualisieren / neue Kopie');
    }
    if(data.available){
      updateProgress('available',data.latest);
    }else{
      updateProgress('current',data.current);
      // An identical binary version must never hide the option to create
      // another independent instance with its own settings and HTTP port.
      const createCopy=window.confirm(releaseText(
        'Версия '+data.current+' уже установлена. Установить дополнительную независимую копию?',
        'Version '+data.current+' is already installed. Install another independent copy?',
        'Verzija '+data.current+' već je instalirana. Instalirati dodatnu neovisnu kopiju?',
        'Version '+data.current+' ist bereits installiert. Weitere unabhängige Kopie installieren?'));
      if(createCopy)window.setTimeout(()=>installBinaryUpdate(true),0);
    }
  }catch(e){updateProgress('error',String(e?.message||e));}
  finally{setUpdateButtonBusy(button,false);updateRequestBusy=false;}
}
async function watchBinaryUpdate(version){
  // The update worker may terminate the old HTTP server during systemd restart.
  let offlineSeen=false;
  for(let attempt=0;attempt<180;attempt++){
    await new Promise(resolve=>setTimeout(resolve,2000));
    try{
      const response=await fetch('/api/update/status',{cache:'no-store',credentials:'same-origin'});
      if(!response.ok)throw Error('Status unavailable');
      const data=await response.json();
      if(data.phase==='error'){updateProgress('error',releaseText(
        'См. /var/log/dvbstreamer5-update.log',
        'See /var/log/dvbstreamer5-update.log',
        'Pogledajte /var/log/dvbstreamer5-update.log','Siehe /var/log/dvbstreamer5-update.log'));return;}
      if(data.phase==='done'){
        updateProgress('done',version);
        // A successful replacement can restart the web server before this response.
        window.setTimeout(()=>window.location.reload(),1500);
        return;
      }
      if(['downloading','verifying','installing','restarting'].includes(data.phase))
        updateProgress(data.phase,version);
      if(offlineSeen&&data.phase==='idle'){
        updateProgress('installing',version);
      }
    }catch(_){
      offlineSeen=true;
      updateProgress('installing',version);
    }
  }
  updateProgress('error',releaseText('Проверка времени ожидания: см. журнал','Status timeout: inspect log','Isteklo vrijeme: provjerite zapisnik','Zeitüberschreitung: Protokoll prüfen'));
}
async function installBinaryUpdate(forceNewCopy=false){
  if(!latestVerifiedUpdate||updateRequestBusy)return;
  const version=latestVerifiedUpdate;
  const choice=forceNewCopy?'2':window.prompt(releaseText(
    'Выберите действие: 1 — обновить эту копию; 2 — установить дополнительную копию.',
    'Choose action: 1 — update this copy; 2 — install an additional copy.',
    'Odaberite radnju: 1 — ažuriraj ovu kopiju; 2 — instaliraj dodatnu kopiju.',
    'Aktion wählen: 1 — diese Kopie aktualisieren; 2 — weitere Kopie installieren.'),'1');
  if(choice===null)return;
  if(choice!=='1'&&choice!=='2'){
    window.alert(releaseText('Неверный выбор','Invalid selection','Neispravan odabir','Ungültige Auswahl'));
    return;
  }
  const newCopy=choice==='2';
  let requestedPort=0;
  if(newCopy){
    const entered=window.prompt(releaseText(
      'HTTP-порт для новой независимой копии (1024–65535):',
      'HTTP port for the additional independent copy (1024–65535):',
      'HTTP port dodatne neovisne kopije (1024–65535):',
      'HTTP-Port für die zusätzliche unabhängige Kopie (1024–65535):'),'9001');
    if(entered===null)return;
    if(!/^[0-9]{4,5}$/.test(entered)||Number(entered)<1024||Number(entered)>65535){
      window.alert(releaseText('Недопустимый порт','Invalid port','Neispravan port','Ungültiger Port'));
      return;
    }
    requestedPort=Number(entered);
  }
  const question=newCopy
    ? releaseText('Создать отдельную копию на порту '+requestedPort+'?',
      'Install independent copy on port '+requestedPort+'?',
      'Instalirati neovisnu kopiju na portu '+requestedPort+'?',
      'Unabhängige Kopie auf Port '+requestedPort+' installieren?')
    : releaseText('Обновить только текущую копию? Её потоки временно прервутся.',
      'Update only this copy? Its streams will restart.',
      'Ažurirati samo ovu kopiju? Njezini streamovi će se ponovno pokrenuti.',
      'Nur diese Kopie aktualisieren? Ihre Streams werden neu gestartet.');
  if(!window.confirm(question))return;
  updateRequestBusy=true;
  const checkButton=document.getElementById('checkReleaseButton');
  const installButton=document.getElementById('installReleaseButton');
  setUpdateButtonBusy(checkButton,true);
  setUpdateButtonBusy(installButton,true);
  updateProgressDismissed=false;
  updateProgress('starting',version);
  try{
    const response=await fetch('/api/update/install',{
      method:'POST',credentials:'same-origin',
      headers:{'X-Requested-With':'DVBStreamer5','Content-Type':'application/json'},
      body:JSON.stringify(newCopy?{mode:'new',port:requestedPort}:{mode:'current'})
    });
    const data=await response.json();
    if(!response.ok||data.result!=='started')throw Error(data.error||'Update unavailable');
    updateProgress('downloading',version);
    await watchBinaryUpdate(version);
  }catch(e){updateProgress('error',String(e?.message||e));}
  finally{
    setUpdateButtonBusy(checkButton,false);
    setUpdateButtonBusy(installButton,false);
    updateRequestBusy=false;
  }
}
async function uninstallThisInstance(){
  // Only an administrator of this copy can request removal. The server
  // independently binds the confirmation to its own instance identity.
  let identity;
  try{
    const response=await fetch('/api/instance/identity',{
      cache:'no-store',credentials:'same-origin'
    });
    identity=await response.json();
    if(!response.ok||identity.result!=='ok')throw Error(identity.error||'Unavailable');
  }catch(error){
    window.alert(releaseText(
      'Не удалось определить текущую копию: ','Could not identify this copy: ',
      'Nije moguće identificirati ovu kopiju: ','Diese Kopie konnte nicht identifiziert werden: '
    )+String(error?.message||error));
    return;
  }
  const instance=String(identity.instance||'');
  const port=Number(identity.port);
  const warning=releaseText(
    'Полностью удалить ТОЛЬКО эту копию DVBStreamer5 ('+instance+', HTTP '+port+')? Все её каналы остановятся; настройки и данные будут удалены. Остальные копии останутся работать. Введите DELETE:',
    'Permanently remove ONLY this DVBStreamer5 copy ('+instance+', HTTP '+port+')? Its streams stop and its settings and data are deleted. Other copies keep running. Type DELETE:',
    'Trajno ukloniti SAMO ovu kopiju DVBStreamer5 ('+instance+', HTTP '+port+')? Njezini tokovi prestat će raditi, a postavke i podaci bit će izbrisani. Ostale kopije nastavljaju raditi. Upišite DELETE:',
    'NUR diese DVBStreamer5-Kopie ('+instance+', HTTP '+port+') vollständig entfernen? Ihre Streams stoppen, ihre Einstellungen und Daten werden gelöscht. Andere Kopien laufen weiter. DELETE eingeben:');
  if(window.prompt(warning)!=='DELETE')return;
  if(!window.confirm(releaseText(
    'Последнее подтверждение: безвозвратно удалить экземпляр '+instance+'?',
    'Final confirmation: permanently uninstall instance '+instance+'?',
    'Završna potvrda: trajno ukloniti instancu '+instance+'?',
    'Letzte Bestätigung: Instanz '+instance+' endgültig entfernen?')))return;
  try{
    const response=await fetch('/api/instance/uninstall',{
      method:'POST',credentials:'same-origin',
      headers:{'X-Requested-With':'DVBStreamer5','Content-Type':'application/json'},
      body:JSON.stringify({instance,confirmation:'DELETE'})
    });
    const data=await response.json();
    if(!response.ok||data.result!=='scheduled')
      throw Error(data.error||'Uninstall scheduling failed');
    window.alert(releaseText(
      'Удаление этой копии запланировано. Веб-интерфейс скоро отключится.',
      'Removal of this copy scheduled. This web interface will disconnect.',
      'Uklanjanje ove kopije je zakazano. Ovo web-sučelje će se prekinuti.',
      'Entfernung dieser Kopie geplant. Diese Weboberfläche wird getrennt.'));
  }catch(error){
    window.alert(releaseText('Не удалось удалить: ','Uninstall failed: ',
      'Deinstalacija nije uspjela: ','Deinstallation fehlgeschlagen: ')+
      String(error?.message||error));
  }
}
async function restartProgram() {
  if (!window.confirm(caBackendUiText(
    'Принудительно перезапустить эту копию DVBStreamer5? Все её потоки будут прерваны.',
    'Force restart this DVBStreamer5 instance? All its streams will be interrupted.',
    'Prisilno ponovno pokrenuti ovu instancu DVBStreamer5? Svi njezini tokovi bit će prekinuti.',
    'Diese DVBStreamer5-Instanz zwangsweise neu starten? Alle ihre Streams werden unterbrochen.'))) return;
  const button = document.querySelector('.restart-button');
  const oldText = button?.textContent;
  if (button) {
    button.disabled = true;
    button.textContent = t('restarting');
  }
  const generation = async () => {
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), 900);
    try {
      const response = await fetch('/health', {cache:'no-store', signal:controller.signal});
      return response.ok ? response.headers.get('X-DVBStreamer5-Generation') : null;
    } finally {
      clearTimeout(timer);
    }
  };
  try {
    const previous = await generation();
    if (!previous) throw new Error(caBackendUiText(
      'Не получен идентификатор процесса (/health).',
      'Missing process generation (/health).',
      'Nedostaje identifikator procesa (/health).',
      'Prozesskennung fehlt (/health).'));
    // The security policy requires this header for cookie-authenticated
    // requests without Origin. Keep cross-site and admin checks unchanged.
    let response = null;
    const postController = new AbortController();
    const postTimer = setTimeout(() => postController.abort(), 10000);
    try {
      response = await fetch('/api/restart-program', {
        method:'POST', cache:'no-store',
        headers:{'X-Requested-With':'DVBStreamer5'}, signal:postController.signal
      });
    } catch (_) {
      // Delivery is uncertain: the old service could have disappeared.
      // Do not send a second restart request; verify the new generation.
    } finally {
      clearTimeout(postTimer);
    }
    if (response) {
      let result = null;
      try { result = await response.json(); } catch (_) {}
      if (!response.ok || (result && (result.result !== 'restarting' || result.scheduled !== true)))
        throw new Error('HTTP ' + response.status + (result?.error ? ': ' + result.error : ''));
    }
    for (let attempt = 0; attempt < 60; attempt++) {
      await new Promise(resolve => setTimeout(resolve, 500));
      let current = null;
      try { current = await generation(); } catch (_) {}
      if (current && current !== previous) {
        window.location.reload();
        return;
      }
    }
    throw new Error(caBackendUiText(
      'Новый процесс не обнаружен через /health.',
      'New process not detected via /health.',
      'Novi proces nije otkriven putem /health.',
      'Kein neuer Prozess über /health erkannt.'));
  } catch (error) {
    uiError(caBackendUiText(
      'Перезапуск не подтверждён. Проверьте состояние службы.',
      'Restart not confirmed. Check the service status.',
      'Ponovno pokretanje nije potvrđeno. Provjerite stanje servisa.',
      'Neustart nicht bestätigt. Prüfen Sie den Dienststatus.') +
      ' ' + String(error?.message || error));
    console.warn('Program restart:', error);
  } finally {
    if (button) { button.disabled = false; button.textContent = oldText; }
  }
}
function mptsConfigOnly(output) {
  return {
    id:String(output?.id || ''),
    name:String(output?.name || output?.id || ''),
    output_host:String(output?.output_host || '239.255.20.1'),
    output_port:Number(output?.output_port || 5000),
    interface_address:String(output?.interface_address || ''),
    auto_start:!!output?.auto_start,
    transport_stream_id:Number(output?.transport_stream_id || 1),
    original_network_id:Number(output?.original_network_id || 1),
    service_id_base:Number(output?.service_id_base || 1),
    pmt_pid_base:Number(output?.pmt_pid_base || 4096),
    services:Array.isArray(output?.services) ? output.services.map(service => ({
      stream_id:String(service?.stream_id || ''),
      service_id:Number(service?.service_id || 0)
    })).filter(service => service.stream_id) : []
  };
}
async function fetchMptsStatus() {
  const data = await fetchJson('/api/mpts/status', {cache:'no-store'}, 10000);
  mptsState = data && Array.isArray(data.outputs) ? data : {outputs:[]};
  return mptsState;
}
function renderMptsList() {
  const outputs = mptsState.outputs || [];
  const rows = outputs.length ? outputs.map((output,index) => {
    const runtimeServices = Array.isArray(output.runtime_services) ? output.runtime_services : [];
    const ready = runtimeServices.filter(service => service.ready).length;
    const configured = Array.isArray(output.services) ? output.services.length : runtimeServices.length;
    const active = !!output.active;
    return `<div class="mpts-row" data-mpts-output-id="${escapeHtmlValue(output.id)}">
      <div class="mpts-name" title="${escapeHtmlValue(output.name || output.id)}">${escapeHtmlValue(output.name || output.id)}</div>
      <div class="mpts-endpoint">${escapeHtmlValue(output.output_host || '')}:${Number(output.output_port || 0)}</div>
      <div class="mpts-services">${ready}/${configured} сервисов</div>
      <span class="mpts-state ${active?'on':'off'}" title="${active?'Работает':'Остановлен'}" aria-label="${active?'Работает':'Остановлен'}">${active?'':'Остановлен'}</span>
      <div class="mpts-actions">
        <button class="button-secondary" onclick="mptsActionByIndex(${index},'${active?'stop':'start'}')">${active?'Стоп':'Старт'}</button>
        <button class="button-secondary" onclick="openMptsEditor(${index})">Ред.</button>
        <button class="button-danger" onclick="deleteMptsOutput(${index})">Удалить</button>
      </div>
    </div>`;
  }).join('') : `<div class="mpts-empty">MPTS-выходы ещё не созданы</div>`;
  openModal(`
    <h2>MPTS</h2>
    <div class="mpts-hint">Отдельный пакетный мультиплексор объединяет выбранные выходные SPTS в один MPEG-TS. PCR/PTS/DTS медиапакетов не переписываются; исходные PAT/PMT/SDT заменяются общей таблицей MPTS, null-пакеты отдельных каналов отбрасываются.</div>
    <div class="mpts-toolbar"><strong>MPTS-выходы</strong><button class="button-primary" onclick="openMptsEditor(-1)">+ Добавить MPTS</button></div>
    <div class="mpts-list">${rows}</div>
    <div class="modal-actions"><button class="button-secondary" onclick="closeModal()">${t('close')}</button></div>
  `);
  document.getElementById('modalContent').className = 'modal-content mpts-modal';
}
async function openMptsModal() {
  try {
    await fetchMptsStatus();
    renderMptsList();
  } catch (error) {
    uiError(error?.message || error);
  }
}
function openMptsEditor(index) {
  const existing = index >= 0 ? mptsState.outputs[index] : null;
  const output = mptsConfigOnly(existing || {
    id:`mpts-${Date.now()}`, name:'MPTS', output_host:'239.255.20.1', output_port:5000,
    interface_address:'', auto_start:false, transport_stream_id:1,
    original_network_id:1, service_id_base:1, pmt_pid_base:4096, services:[]
  });
  const selected = new Map(output.services.map(service => [String(service.stream_id), Number(service.service_id || 0)]));
  const localIds = new Set((state.streams||[]).map(s=>String(s.id)));
  const unboundServices = output.services.filter(s=>!localIds.has(String(s.stream_id)));
  const runtimeById = new Map((existing?.runtime_services || []).map(service => [String(service.stream_id), service]));
  const interfaceOptions = [`<option value="">Auto</option>`].concat((state.interfaces || []).map(iface =>
    `<option value="${escapeHtmlValue(iface.address || '')}" ${(iface.address||'')===output.interface_address?'selected':''}>${escapeHtmlValue(iface.name || '')}${iface.address?` (${escapeHtmlValue(iface.address)})`:''}</option>`
  )).join('');
  const serviceRows = (state.streams || []).map(stream => {
    const id = String(stream.id || '');
    const checked = selected.has(id);
    const runtime = runtimeById.get(id);
    const runtimeText = runtime ? (runtime.ready ? `готов · SID ${runtime.service_id} · PMT ${runtime.pmt_pid}` : 'ожидание PSI') : '';
    return `<label class="mpts-service-row">
      <input class="mpts-service-check" type="checkbox" data-stream-id="${escapeHtmlValue(id)}" ${checked?'checked':''}/>
      <span>${escapeHtmlValue(stream.name || id)}</span>
      <input class="mpts-service-sid" data-stream-id="${escapeHtmlValue(id)}" type="number" min="0" max="65535" value="${checked ? selected.get(id) : 0}" title="SID MPTS, 0 = автоматически"/>
      <span class="mpts-runtime ${runtime?.ready?'ready':''}">${escapeHtmlValue(runtimeText)}</span>
    </label>`;
  }).join('') || `<div class="mpts-empty">Сначала создайте каналы</div>`;
  openModal(`
    <h2>${existing?'Редактирование MPTS':'Новый MPTS'}</h2>
    <input id="mptsEditId" type="hidden" value="${escapeHtmlValue(output.id)}" />
    <input id="mptsEditIndex" type="hidden" value="${index}" />
    <div class="form-grid">
      <div class="form-row"><label>Имя</label><input id="mptsName" value="${escapeHtmlValue(output.name)}" /></div>
      <div class="form-row"><label>IP назначения</label><input id="mptsHost" value="${escapeHtmlValue(output.output_host)}" placeholder="239.255.20.1" /></div>
      <div class="form-row"><label>Порт</label><input id="mptsPort" type="number" min="1" max="65535" value="${output.output_port}" /></div>
      <div class="form-row"><label>Интерфейс выхода</label><select id="mptsInterface">${interfaceOptions}</select></div>
      <label class="checkbox-inline"><input id="mptsAutoStart" type="checkbox" ${output.auto_start?'checked':''}/><span>Автозапуск MPTS</span></label>
    </div>
    <h3>Каналы MPTS</h3>
    ${unboundServices.length?
      '<div class="mpts-hint" style="color:#e4bd76">'+
      tileClipboardText('Вставленные каналы не найдены на этом сервере. Выберите новые каналы:',
        'Imported channels not found here. Select local channels:',
        'Uvezeni kanali nisu pronađeni. Odaberite lokalne kanale:',
        'Importierte Kanäle fehlen hier. Lokale Kanäle auswählen:')+
      ' '+escapeHtmlValue(unboundServices.slice(0,12).map(s=>s.stream_id).join(', '))+
      '</div>':''}
    <div class="mpts-hint">SID = 0 означает автоматическую нумерацию от базового SID. Порядок сервисов соответствует порядку каналов в конфигурации.</div>
    <div class="mpts-service-picker">${serviceRows}</div>
    <details class="mpts-advanced"><summary>Расширенные параметры PSI</summary>
      <div class="form-grid">
        <div class="form-row"><label>TSID</label><input id="mptsTsid" type="number" min="1" max="65535" value="${output.transport_stream_id}" /></div>
        <div class="form-row"><label>ONID</label><input id="mptsOnid" type="number" min="1" max="65535" value="${output.original_network_id}" /></div>
        <div class="form-row"><label>Базовый SID</label><input id="mptsSidBase" type="number" min="1" max="65535" value="${output.service_id_base}" /></div>
        <div class="form-row"><label>Базовый PMT PID</label><input id="mptsPmtBase" type="number" min="32" max="8190" value="${output.pmt_pid_base}" /></div>
      </div>
    </details>
    <div class="modal-actions">
      <button class="button-secondary" onclick="renderMptsList()">Назад</button>
      <button class="button-primary" onclick="saveMptsEditor()">${t('save')}</button>
    </div>
  `);
  document.getElementById('modalContent').className = 'modal-content mpts-modal';
}
async function saveMptsEditor() {
  const index = Number(document.getElementById('mptsEditIndex')?.value ?? -1);
  const services = [...document.querySelectorAll('.mpts-service-check:checked')].map(check => {
    const id = String(check.dataset.streamId || '');
    const sid = Number(document.querySelector(`.mpts-service-sid[data-stream-id="${CSS.escape(id)}"]`)?.value || 0);
    return {stream_id:id, service_id:Number.isFinite(sid) ? Math.max(0, Math.min(65535, sid)) : 0};
  }).filter(service => service.stream_id);
  if (!services.length) { uiError('Выберите хотя бы один канал для MPTS'); return; }
  const output = {
    id:String(document.getElementById('mptsEditId')?.value || `mpts-${Date.now()}`),
    name:String(document.getElementById('mptsName')?.value || 'MPTS').trim() || 'MPTS',
    output_host:String(document.getElementById('mptsHost')?.value || '').trim(),
    output_port:Number(document.getElementById('mptsPort')?.value || 5000),
    interface_address:String(document.getElementById('mptsInterface')?.value || ''),
    auto_start:!!document.getElementById('mptsAutoStart')?.checked,
    transport_stream_id:Number(document.getElementById('mptsTsid')?.value || 1),
    original_network_id:Number(document.getElementById('mptsOnid')?.value || 1),
    service_id_base:Number(document.getElementById('mptsSidBase')?.value || 1),
    pmt_pid_base:Number(document.getElementById('mptsPmtBase')?.value || 4096),
    services
  };
  if (!output.output_host || output.output_port < 1 || output.output_port > 65535) {
    uiError('Укажите корректный IP и порт MPTS'); return;
  }
  const outputs = (mptsState.outputs || []).map(mptsConfigOnly);
  if (index >= 0 && index < outputs.length) outputs[index] = output; else outputs.push(output);
  try {
    const result = await fetchJson('/api/mpts/save', {
      method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({outputs})
    }, 15000);
    if (result.result !== 'ok') throw new Error(result.error || 'Не удалось сохранить MPTS');
    mptsState = result;
    renderMptsList();
  } catch (error) { uiError(error?.message || error); }
}
async function deleteMptsOutput(index) {
  const output = mptsState.outputs?.[index];
  if (!output) return;
  if (!confirm(`Удалить MPTS «${output.name || output.id}»?`)) return;
  const outputs = (mptsState.outputs || []).map(mptsConfigOnly).filter((_,i) => i !== index);
  try {
    const result = await fetchJson('/api/mpts/save', {
      method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({outputs})
    }, 15000);
    if (result.result !== 'ok') throw new Error(result.error || 'Не удалось удалить MPTS');
    mptsState = result;
    renderMptsList();
  } catch (error) { uiError(error?.message || error); }
}
async function mptsActionByIndex(index, action) {
  const id = String(mptsState.outputs?.[index]?.id || '');
  if (!id) { uiError('MPTS output not found'); return; }
  try {
    const result = await fetchJson('/api/mpts/action', {
      method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({id,action})
    }, 15000);
    if (result.result !== 'ok') throw new Error(result.error || `MPTS ${action} failed`);
    mptsState = result;
    renderMptsList();
  } catch (error) { uiError(error?.message || error); }
}
function openNetworkModal() {
  document.getElementById('modalContent').className = 'modal-content network-modal';
  const secureProxyText=(ru,en,hr)=>language==='ru'?ru:language==='hr'?hr:en;
  document.getElementById('modalContent').innerHTML = modalCloseButton() + `
    <h2>${t('networkLoad')}</h2>
    <table class="network-table"><thead><tr><th>${t('interface')}</th><th>${t('incoming')}</th><th>${t('outgoing')}</th><th>${t('udpInputFilter')}</th></tr></thead><tbody id="networkTableBody"></tbody></table>
    <div style="margin:14px 0;padding:12px;border:1px solid var(--border-color,#53657b);border-radius:10px">
      <label style="display:flex;align-items:center;gap:10px;cursor:pointer">
        <input type="checkbox" id="trustLocalProxyRealIp" style="width:18px;height:18px;margin:0;flex:none" onchange="saveTrustedProxySetting(this)">
        <span>${secureProxyText('Доверять реальному IP от локального HTTPS-прокси',
          'Trust real client IP from local HTTPS proxy',
          'Vjeruj stvarnoj IP adresi iz lokalnog HTTPS proxyja')}</span>
      </label>
      <p style="font-size:12px;line-height:1.5;opacity:.82">
        ${secureProxyText('По умолчанию выключено. При включении используется только X-Real-IP от 127.0.0.1 или ::1. Прямые клиенты не могут подменить IP заголовком. Неверная конфигурация прокси может нарушить IP-фильтрацию.',
          'Off by default. Only X-Real-IP from 127.0.0.1 or ::1 is trusted. Direct clients cannot spoof their IP using headers. Misconfigured proxies may disrupt IP filtering.',
          'Zadano isključeno. Vjeruje se samo X-Real-IP s 127.0.0.1 ili ::1. Izravni klijenti ne mogu lažirati IP zaglavljem. Pogrešna konfiguracija proxyja može ometati IP filtriranje.')}
      </p>
    </div>
    <div class="modal-actions"><button class="button-secondary" onclick="closeNetworkModal()">${t('close')}</button></div>
  `;
  document.getElementById('modal').classList.add('active');
  fetchSystemMetrics();
  fetchJson('/api/security/proxy',{},8000).then(result=>{
    const input=document.getElementById('trustLocalProxyRealIp');
    if(input)input.checked=result.trust_local_proxy_real_ip===true;
  }).catch(error=>console.warn('Proxy security settings:',error));
}
// Certificate Manager is a separate modal, not part of the network monitor.
function openTlsCertificateModal(){
  document.getElementById('modalContent').className='modal-content network-modal tls-modal';
  const secureProxyText=(ru,en,hr)=>language==='ru'?ru:language==='hr'?hr:en;
  document.getElementById('modalContent').innerHTML=modalCloseButton()+`
    <section style="margin:16px 0;padding:14px;border:1px solid var(--border-color,#52637d);border-radius:10px">
      <h3>${secureProxyText('SSL / TLS сертификаты','SSL / TLS certificates','SSL / TLS certifikati')}</h3>
      <p style="font-size:12px;opacity:.85">
        ${secureProxyText('HTTPS работает через локальный Nginx-прокси. Действующий HTTP-порт и потоки не изменяются.',
          'HTTPS is terminated by the local Nginx proxy; the existing HTTP port and streams are unchanged.',
          'HTTPS završava na lokalnom Nginx proxyju; postojeći HTTP port i tokovi ostaju nepromijenjeni.')}
      </p>
      <label style="display:block;margin:8px 0">${secureProxyText('Домен сервера','Server domain','Domena poslužitelja')}
        <input id="tlsManagedDomain" placeholder="blumen.zapto.org" autocomplete="off">
      </label>
      <label style="display:block;margin:8px 0">${secureProxyText('HTTPS-порт','HTTPS port','HTTPS priključak')}
        <input id="tlsManagedPort" type="number" min="1" max="65535" value="9443">
      </label>
      <div style="padding:9px 0">
        <strong>${secureProxyText('Самоподписанный SSL','Self-signed SSL','Samopotpisani SSL')}</strong>
        <p style="font-size:12px;opacity:.8">${secureProxyText('Отдельный модуль: создаёт новый сертификат на 365 дней и переключает HTTPS. При этом автообновление Let’s Encrypt отключается.',
          'Independent module: creates a 365-day certificate and switches HTTPS. Automatic Let’s Encrypt renewal is disabled.',
          'Neovisni modul: stvara certifikat na 365 dana i prebacuje HTTPS. Automatska Let’s Encrypt obnova se isključuje.')}</p>
        <button class="button-secondary" type="button" id="tlsSelfSignedButton" onclick="createManagedSelfSignedTls()">
          ${secureProxyText('Создать самоподписанный сертификат','Create self-signed certificate','Stvori samopotpisani certifikat')}
        </button>
      </div>
      <div style="border-top:1px solid var(--border-color,#53657b);padding-top:12px;margin-top:8px">
        <strong>Let’s Encrypt</strong>
        <label style="display:block;margin:9px 0">${secureProxyText('Email для Let’s Encrypt','Let’s Encrypt email','E-pošta za Let’s Encrypt')}
          <input id="tlsManagedEmail" type="email" placeholder="admin@example.org" autocomplete="email">
        </label>
        <label style="display:flex;align-items:center;justify-content:flex-start;gap:9px;cursor:pointer">
          <input id="tlsManagedAutoRenew" type="checkbox" style="width:18px;height:18px;min-width:18px;flex:none;margin:0" onchange="toggleManagedLetsEncrypt(this)">
          <span>${secureProxyText('Получать и автоматически обновлять сертификаты Let’s Encrypt',
            'Obtain and automatically renew Let’s Encrypt certificates',
            'Izdaj i automatski obnavljaj Let’s Encrypt certifikate')}</span>
        </label>
        <p style="font-size:12px;opacity:.8">${secureProxyText('Для выпуска нужен публичный DNS и доступный извне TCP/80. Проверка раз в сутки. Если выпуск не удался, остаётся текущий сертификат и запланирован повтор.',
          'A public DNS name and reachable TCP/80 are required. Daily renewal checks. On failure, the current certificate remains active and retry is scheduled.',
          'Potrebni su javni DNS i dostupan TCP/80. Provjera je dnevna. Pri neuspjehu postojeći certifikat ostaje aktivan i pokušaj se ponavlja.')}</p>
      </div>
      <p id="tlsManagedStatus" role="status" style="font-size:12px;line-height:1.5;opacity:.9">
        ${secureProxyText('Получение состояния сертификатов…','Loading certificate status…','Učitavanje stanja certifikata…')}
      </p>
    </section>
    <div class="modal-actions"><button class="button-secondary" onclick="closeNetworkModal()">${t('close')}</button></div>
  `;
  document.getElementById('modal').classList.add('active');
  refreshManagedTlsStatus();
}
async function saveTrustedProxySetting(control){
  if(!control||control.disabled)return;
  const desired=control.checked;
  control.disabled=true;
  try{
    const result=await fetchJson('/api/security/proxy',{
      method:'POST',
      headers:{'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'},
      body:JSON.stringify({trust_local_proxy_real_ip:desired})
    },10000);
    if(result.result!=='ok')throw Error(result.error||'Cannot save proxy settings');
    control.checked=result.trust_local_proxy_real_ip===true;
  }catch(error){
    control.checked=!desired;
    uiError(error.message||String(error));
  }finally{control.disabled=false;}
}

function tlsManagedFields(){
  return {
    domain:document.getElementById('tlsManagedDomain')?.value?.trim()||'',
    email:document.getElementById('tlsManagedEmail')?.value?.trim()||'',
    https_port:Number(document.getElementById('tlsManagedPort')?.value||9443)
  };
}
function tlsManagedText(ru,en,hr){
  return language==='ru'?ru:language==='hr'?hr:en;
}
function tlsManagedLabel(value){
  const map={
    idle:['Ожидание','Idle','Mirovanje'],
    running:['Выполняется','Running','Pokrenuto'],
    ok:['Готово','Ready','Spremno'],
    error:['Ошибка','Error','Pogreška'],
    warning:['Предупреждение','Warning','Upozorenje'],
    none:['Нет','None','Nema'],
    selfsigned:['Самоподписанный','Self-signed','Samopotpisani'],
    letsencrypt:['Let’s Encrypt','Let’s Encrypt','Let’s Encrypt'],
    fallback:['Резервный сертификат','Fallback certificate','Rezervni certifikat'],
    self_signed:['Самоподписанный','Self-signed','Samopotpisani'],
    installing_nginx:['Установка Nginx','Installing Nginx','Instalacija Nginxa'],
    installing_certbot:['Установка Certbot','Installing Certbot','Instalacija Certbota'],
    generating:['Генерация сертификата','Generating certificate','Stvaranje certifikata'],
    requesting:['Запрос сертификата','Requesting certificate','Zahtjev za certifikat'],
    selfsigned_certificate_active:['Самоподписанный сертификат активен',
      'Self-signed certificate active','Samopotpisani certifikat je aktivan'],
    letsencrypt_certificate_active:['Сертификат Let’s Encrypt активен',
      'Let’s Encrypt certificate active','Let’s Encrypt certifikat je aktivan'],
    acme_failed_retry_scheduled:['Let’s Encrypt недоступен, запланирована повторная попытка',
      'Let’s Encrypt failed; retry scheduled','Let’s Encrypt nije uspio; zakazan ponovni pokušaj'],
    auto_renew_disabled:['Автообновление выключено',
      'Auto-renewal disabled','Automatska obnova isključena'],
    nginx_config_unmanaged:['Обнаружена чужая конфигурация Nginx',
      'Unmanaged Nginx configuration detected','Pronađena tuđa Nginx konfiguracija'],
    legacy_tls_proxy_port_conflict:['HTTPS-порт занят старой TLS-настройкой DVBStreamer5',
      'HTTPS port conflicts with legacy DVBStreamer5 TLS setup',
      'HTTPS priključak koristi stara DVBStreamer5 TLS konfiguracija'],
    certbot_install_failed:['Не удалось установить Certbot',
      'Failed to install Certbot','Instalacija Certbota nije uspjela'],
    certbot_unavailable_retry_scheduled:['Certbot недоступен, HTTPS работает с резервным сертификатом; повтор запланирован','Certbot unavailable; fallback HTTPS is active and retry is scheduled','Certbot nije dostupan; pričuvni HTTPS radi i novi pokušaj je zakazan'],
    nginx_config_invalid:['Ошибка конфигурации Nginx, выполнен откат','Invalid Nginx configuration; changes reverted','Neispravna Nginx konfiguracija; promjene su poništene'],
    certificate_key_mismatch:['Сертификат не соответствует закрытому ключу','Certificate does not match private key','Certifikat se ne podudara s privatnim ključem'],
    certificate_expired:['Сертификат истёк или скоро истечёт','Certificate expired or expiring','Certifikat je istekao ili uskoro istječe'],
    nginx_install_failed:['Не удалось установить Nginx','Failed to install Nginx','Instalacija Nginxa nije uspjela'],
    timer_enable_failed:['Не удалось включить автопродление','Cannot enable automatic renewal','Nije moguće uključiti automatsku obnovu'],
    activation_failed:['Ошибка подключения сертификата; предыдущий восстановлен','Certificate activation failed; previous one restored','Aktivacija certifikata nije uspjela; prethodni je vraćen'],
    invalid_ports:['Недопустимые порты HTTP/HTTPS','Invalid HTTP/HTTPS ports','Neispravni HTTP/HTTPS priključci'],
    invalid_port:['Недопустимый порт','Invalid port','Neispravan priključak'],
    invalid_arguments:['Недопустимые параметры','Invalid parameters','Neispravni parametri'],
    openssl_generation_failed:['Не удалось создать самоподписанный сертификат','Failed to generate self-signed certificate','Izrada samopotpisanog certifikata nije uspjela'],
    'Cannot launch TLS systemd worker':['Не удалось запустить TLS-процесс','Cannot start TLS systemd worker','Nije moguće pokrenuti TLS systemd proces'],
    'Invalid certificate domain':['Недопустимый домен сертификата','Invalid certificate domain','Neispravna domena certifikata'],
    'Invalid proxy port':['Недопустимый HTTPS-порт','Invalid HTTPS proxy port','Neispravan HTTPS proxy priključak'],
    'Valid public domain and email are required for Let’s Encrypt':['Для Let’s Encrypt нужны правильный домен и email','Valid public domain and email are required for Let’s Encrypt','Za Let’s Encrypt potrebni su ispravna domena i e-pošta'],
    'TLS modules are not installed; install V546 portable bundle':['Установите portable V546 с TLS-модулями','Install portable V546 with TLS modules','Instalirajte prijenosnu verziju V546 s TLS modulima'],
    invalid_domain:['Недопустимый домен','Invalid domain','Neispravna domena'],
    invalid_email:['Недопустимый email','Invalid email','Neispravna e-pošta'],
    nginx_reload_failed:['Ошибка обновления Nginx',
      'Nginx reload failed','Ponovno učitavanje Nginxa nije uspjelo']
  };
  const langIndex=language==='ru'?0:language==='hr'?2:1;
  return map[String(value)]?.[langIndex]||String(value||'');
}
async function refreshManagedTlsStatus(){
  const label=document.getElementById('tlsManagedStatus');
  if(!label)return;
  try{
    const data=await fetchJson('/api/tls/status',{},8000);
    if(!document.getElementById('tlsManagedStatus'))return;
    const checkbox=document.getElementById('tlsManagedAutoRenew');
    const selfButton=document.getElementById('tlsSelfSignedButton');
    if(checkbox)checkbox.disabled=!data.module_installed;
    if(selfButton)selfButton.disabled=!data.module_installed;
    if(checkbox && !checkbox.dataset.pending && data.phase!=='running')checkbox.checked=data.auto_renew===true;
    if(data.domain && !document.getElementById('tlsManagedDomain').value)
      document.getElementById('tlsManagedDomain').value=data.domain;
    label.textContent=(data.module_installed
      ? tlsManagedText('Состояние','Status','Stanje')+': '+tlsManagedLabel(data.phase||'idle')+
        ' · '+tlsManagedLabel(data.mode||'none')+
        (data.issuer?' · '+tlsManagedLabel(data.issuer):'')+
        (data.expires?' · '+tlsManagedText('Истекает','Expires','Istječe')+': '+data.expires:'')+
        (data.message?' · '+tlsManagedLabel(data.message):'')
      : tlsManagedText('TLS-модули не установлены. Обновите portable-установку.',
          'TLS modules not installed. Update the portable installation.',
          'TLS moduli nisu instalirani. Ažurirajte prijenosnu instalaciju.'));
  }catch(error){label.textContent=String(error.message||error);}
  if(document.getElementById('tlsManagedStatus'))
    setTimeout(refreshManagedTlsStatus,10000);
}
async function createManagedSelfSignedTls(){
  const btn=document.getElementById('tlsSelfSignedButton');
  if(!btn||btn.disabled)return;
  btn.disabled=true;
  try{
    const data=await fetchJson('/api/tls/selfsigned',{
      method:'POST',
      headers:{'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'},
      body:JSON.stringify(tlsManagedFields())
    },12000);
    if(data.result!=='started')throw Error(data.error||'Cannot start TLS module');
    const label=document.getElementById('tlsManagedStatus');
    if(label)label.textContent=tlsManagedText('Генерация запущена. Проверяйте состояние.',
      'Certificate generation started. Check status.',
      'Izrada certifikata pokrenuta. Provjerite stanje.');
    setTimeout(refreshManagedTlsStatus,3000);
  }catch(error){uiError(tlsManagedLabel(error.message||String(error)));}
  finally{btn.disabled=false;}
}
async function toggleManagedLetsEncrypt(control){
  if(!control||control.disabled)return;
  const enabled=control.checked;
  control.disabled=true;
  control.dataset.pending='yes';
  try{
    const data=await fetchJson('/api/tls/letsencrypt',{
      method:'POST',
      headers:{'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'},
      body:JSON.stringify({...tlsManagedFields(),enabled})
    },12000);
    if(data.result!=='started')throw Error(data.error||'Cannot configure Let’s Encrypt');
    const label=document.getElementById('tlsManagedStatus');
    if(label)label.textContent=tlsManagedText('Изменение настроек запущено.',
      'Certificate settings update started.','Promjena postavki certifikata je pokrenuta.');
    setTimeout(refreshManagedTlsStatus,3500);
  }catch(error){control.checked=!enabled;uiError(tlsManagedLabel(error.message||String(error)));}
  finally{control.disabled=false;delete control.dataset.pending;}
}
function closeNetworkModal() {
  closeModal();
}
function subscriberStreamClassFromIds(streamIds=[]) {
  let hasHd = false;
  let hasSd = false;
  (streamIds || []).forEach(id => {
    const stream = (state.streams || []).find(item => String(item.id) === String(id));
    const name = String(stream?.name || stream?.id || '').toUpperCase();
    if (name.includes('HD')) hasHd = true;
    if (name.includes('SD')) hasSd = true;
  });
  if (hasHd && hasSd) return 'HD+SD';
  if (hasHd) return 'HD';
  if (hasSd) return 'SD';
  return 'OTHER';
}
function subscriberStreamClassRank(streamClass) {
  return {'HD':0, 'HD+SD':1, 'SD':2, 'OTHER':3}[streamClass] ?? 3;
}
function openSubscribersModal() {
  const renderSubscribers = () => {
    const subscribers = state.subscribers || [];
    const rows = subscribers.length ? subscribers.map((subscriber, index) => `
      <div class="subscriber-row" data-index="${index}" data-added-at="${subscriber.added_at || ''}">
        <input data-field="name" value="${subscriber.name || ''}" placeholder="${t('subscriberName')}" />
        <input data-field="primary_ip" value="${subscriber.primary_ip || ''}" placeholder="${t('primaryIp')}" />
        <input data-field="backup_ip" value="${subscriber.backup_ip || ''}" placeholder="${t('backupIp')}" />
        <details class="subscriber-stream-picker">
          <summary id="subscriberStreamsSummary-${index}">${t('streams')} (${(subscriber.stream_ids || []).length}) · ${subscriber.stream_class || subscriberStreamClassFromIds(subscriber.stream_ids || [])}</summary>
          <div class="subscriber-stream-options">
            ${(state.streams || []).map(stream => `<label><input type="checkbox" data-stream-id="${stream.id}" onchange="updateSubscriberStreamSummary(${index})" ${(subscriber.stream_ids || []).includes(stream.id) ? 'checked' : ''} />${stream.name || stream.id}</label>`).join('') || `<span>${t('noStreams')}</span>`}
          </div>
        </details>
        <label class="subscriber-enabled"><input data-field="enabled" type="checkbox" onchange="updateSubscriberStatus(this)" ${subscriber.enabled !== false ? 'checked' : ''} /><span>${subscriber.enabled !== false ? t('enabled') : t('disabled')}</span></label>
        <div class="subscriber-session ${subscriber.session_active ? 'active' : ''}"><span>${subscriber.session_active ? `${t('activeSession')} (${subscriber.active_sessions || 0})` : t('offlineSession')}</span><button class="reset-session" onclick="resetSubscriberSession('${String(subscriber.name || '').replace(/'/g, "\\'")}')">${t('resetSession')}</button></div>
        <button class="remove-subscriber" onclick="removeSubscriber(${index})" aria-label="Remove">×</button>
      </div>
    `).join('') : `<div class="network-empty">${t('noSubscribers')}</div>`;
    openModal(`
      <h2>${t('subscribers')}</h2>
      <div class="checkbox-inline"><input id="subscriberFiltering" type="checkbox" ${state.subscriber_filtering_enabled ? 'checked' : ''} /><span>${t('filtering')}</span></div>
      <div class="subscriber-head"><span>${t('subscriberName')}</span><span>${t('primaryIp')}</span><span>${t('backupIp')}</span><span>${t('streams')}</span><span>${t('enabled')}</span><span>${t('session')}</span><span></span></div>
      <div id="subscriberList" class="subscriber-list">${rows}</div>
      <div id="connectionMonitoring" class="connection-monitor"></div>
      <div class="modal-actions">
        <button class="button-secondary" onclick="addSubscriber()">+ ${t('addSubscriber')}</button>
        <button class="button-secondary" onclick="exportSubscribers()">${t('exportSubscribers')}</button>
        <button class="button-secondary" onclick="closeModal()">${t('cancel')}</button>
        <button id="saveSubscribersButton" class="button-primary save-clean" onclick="saveSubscribers()">${t('save')}</button>
      </div>
    `);
    document.getElementById('modalContent').className = 'modal-content subscriber-modal';
    subscribersModalOpen = true;
    if (!subscriberFormBaseline) {
      subscriberFormBaseline = serializeSubscriberPayload(collectSubscriberPayload());
    }
    wireSubscriberDirtyTracking();
    updateSubscribersSaveButton();
    refreshSubscriberSessions();
  };
  subscriberFormBaseline = '';
  renderSubscribers();
}
function serializeSubscriberPayload(payload) {
  return JSON.stringify(payload);
}
function collectSubscriberPayload() {
  const rows = [...document.querySelectorAll('.subscriber-row')];
  const subscribers = rows.map(row => {
    const value = field => row.querySelector(`[data-field="${field}"]`)?.value.trim() || '';
    return {
      name:value('name'), primary_ip:value('primary_ip'), backup_ip:value('backup_ip'), added_at:row.dataset.addedAt || '',
      enabled:row.querySelector('[data-field="enabled"]')?.checked !== false,
      stream_ids:[...row.querySelectorAll('[data-stream-id]:checked')].map(input=>input.dataset.streamId)
    };
  });
  return {
    filtering_enabled:document.getElementById('subscriberFiltering')?.checked === true,
    subscribers,
    blocked_ips:[...(state.blocked_ips || [])]
  };
}
function wireSubscriberDirtyTracking() {
  const list = document.getElementById('subscriberList');
  list?.addEventListener('input', updateSubscribersSaveButton);
  list?.addEventListener('change', updateSubscribersSaveButton);
  document.getElementById('subscriberFiltering')?.addEventListener('change', updateSubscribersSaveButton);
}
function updateSubscribersSaveButton() {
  const button = document.getElementById('saveSubscribersButton');
  if (!button) return;
  const dirty = serializeSubscriberPayload(collectSubscriberPayload()) !== subscriberFormBaseline;
  button.classList.toggle('save-dirty', dirty);
  button.classList.toggle('save-clean', !dirty);
}
// Client software is a peer's declaration, not authentication.
function subscriberClientSoftware(item) {
  const labels = {
    en:['Client','Unknown','Declared client software'],
    ru:['Клиент','Неизвестен','Заявленная программа клиента'],
    hr:['Klijent','Nepoznat','Prijavljeni klijentski program'],
    de:['Client','Unbekannt','Angegebene Client-Software']
  };
  const l=labels[language]||labels.en;
  return l[0]+': '+(item.client_software||l[1]);
}
function refreshSubscriberSessions() {
  if (!subscribersModalOpen) return;
  const list = document.getElementById('subscriberList');
  if (!list) return;
  (state.subscribers || []).forEach((subscriber, index) => {
    const row = list.querySelector(`.subscriber-row[data-index="${index}"]`);
    const session = row?.querySelector('.subscriber-session');
    const text = session?.querySelector('span');
    if (!session || !text) return;
    const activeStreams = subscriber.active_streams || [];
    const observedSessions = activeStreams.reduce((total, item) => total + Number(item.connections || 0), 0);
    const active = observedSessions > 0;
    session.classList.toggle('active', active);
    const streamText = activeStreams.map(item => {
      const number = Number(item.stream_number || 0);
      const label = number > 0 ? '#' + number + ' ' + (item.stream_name || item.stream_id) : (item.stream_name || item.stream_id);
      return label + ' (' + String(item.protocol || '').toUpperCase() + ' · ' + subscriberClientSoftware(item) + ')';
    }).join(', ');
    text.textContent = active
      ? t('activeSession') + ' (' + observedSessions + ')' + (streamText ? ': ' + streamText : '')
      : t('offlineSession');
    text.title = streamText;
    if (active) {
      const elapsedLabel = document.createElement('span');
      elapsedLabel.className = 'subscriber-elapsed';
      elapsedLabel.textContent = ' · ' + t('connectedFor') + ': ';
      const elapsedClock = document.createElement('strong');
      elapsedClock.className = 'elapsed-clock';
      elapsedClock.dataset.elapsedBase = String(Number(subscriber.connected_seconds || 0));
      elapsedClock.dataset.elapsedSyncedAt = String(Date.now());
      elapsedLabel.appendChild(elapsedClock);
      text.appendChild(elapsedLabel);
    }
  });
  refreshConnectionMonitoring();
}
function refreshConnectionMonitoring() {
  if (!subscribersModalOpen) return;
  const panel = document.getElementById('connectionMonitoring');
  if (!panel) return;
  panel.replaceChildren();

  const heading = document.createElement('div');
  heading.className = 'connection-monitor-head';
  const title = document.createElement('h3');
  title.textContent = t('connectionMonitoring');
  const hint = document.createElement('span');
  hint.className = 'connection-monitor-hint';
  hint.textContent = t('monitoringHint');
  heading.append(title, hint);
  panel.appendChild(heading);

  const columns = document.createElement('div');
  columns.className = 'unknown-connection-head';
  [t('clientIp'), t('streamNumber'), t('protocol'), t('connections'), t('connectedFor'), t('actions')].forEach(label => {
    const cell = document.createElement('span');
    cell.textContent = label;
    columns.appendChild(cell);
  });
  panel.appendChild(columns);

  const unknown = state.unknown_stream_sessions || [];
  if (!unknown.length) {
    const empty = document.createElement('div');
    empty.className = 'network-empty';
    empty.textContent = t('noUnknownConnections');
    panel.appendChild(empty);
  }
  unknown.forEach(item => {
    const row = document.createElement('div');
    row.className = 'unknown-connection-row';
    const number = Number(item.stream_number || 0);
    const values = [
      item.client_ip || '',
      (number > 0 ? '#' + number + ' ' : '') + (item.stream_name || item.stream_id || ''),
      String(item.protocol || '').toUpperCase() + ' · ' + subscriberClientSoftware(item),
      String(Number(item.connections || 0)),
      ''
    ];
    values.forEach((value, index) => {
      const cell = document.createElement('span');
      if (index === 1) cell.className = 'unknown-connection-stream';
      if (index === 4) {
        cell.className = 'elapsed-clock';
        cell.dataset.elapsedBase = String(Number(item.connected_seconds || 0));
        cell.dataset.elapsedSyncedAt = String(Date.now());
      } else {
        cell.textContent = value;
      }
      row.appendChild(cell);
    });
    const actions = document.createElement('span');
    actions.className = 'unknown-connection-actions';
    const add = document.createElement('button');
    add.className = 'button-secondary';
    add.textContent = t('addFromConnection');
    add.addEventListener('click', () => addObservedClient(item.client_ip, item.stream_id));
    const block = document.createElement('button');
    block.className = 'block-client';
    block.textContent = t('blockClient');
    block.addEventListener('click', () => setStreamClientBlocked(item.client_ip, true));
    actions.append(add, block);
    row.appendChild(actions);
    panel.appendChild(row);
  });

  const blockedIps = state.blocked_ips || [];
  if (blockedIps.length) {
    const blockedList = document.createElement('div');
    blockedList.className = 'blocked-ip-list';
    const label = document.createElement('span');
    label.className = 'blocked-ip-label';
    label.textContent = t('blockedIps') + ':';
    blockedList.appendChild(label);
    blockedIps.forEach(ip => {
      const item = document.createElement('span');
      item.className = 'blocked-ip-row';
      const address = document.createElement('span');
      address.textContent = ip;
      const unblock = document.createElement('button');
      unblock.className = 'button-secondary';
      unblock.textContent = t('unblockClient');
      unblock.addEventListener('click', () => setStreamClientBlocked(ip, false));
      item.append(address, unblock);
      blockedList.appendChild(item);
    });
    panel.appendChild(blockedList);
  }
}
async function addObservedClient(ip, streamId) {
  try {
    const payload = collectSubscriberPayload();
    let subscriber = payload.subscribers.find(item => item.primary_ip === ip || item.backup_ip === ip);
    if (!subscriber) {
      subscriber = {
        name:'IP ' + ip,
        primary_ip:ip,
        backup_ip:'',
        added_at:new Date().toISOString().slice(0, 10),
        enabled:true,
        stream_ids:[]
      };
      payload.subscribers.push(subscriber);
    }
    if (streamId && !subscriber.stream_ids.includes(streamId)) subscriber.stream_ids.push(streamId);
    payload.blocked_ips = payload.blocked_ips.filter(item => item !== ip);
    await fetchJson('/api/save-subscribers', {
      method:'POST',
      headers:{'Content-Type':'application/json'},
      body:JSON.stringify(payload)
    });
    await fetchState();
    state.subscribers = payload.subscribers;
    state.blocked_ips = payload.blocked_ips;
    state.unknown_stream_sessions = (state.unknown_stream_sessions || []).filter(item => item.client_ip !== ip);
    openSubscribersModal();
  } catch (error) {
    uiError(error?.message || error);
  }
}
async function setStreamClientBlocked(ip, blocked) {
  try {
    await fetchJson(blocked ? '/api/block-stream-client' : '/api/unblock-stream-client', {
      method:'POST',
      headers:{'Content-Type':'application/json'},
      body:JSON.stringify({ip})
    });
    await fetchState();
    const currentBlocked = state.blocked_ips || [];
    state.blocked_ips = blocked
      ? [...new Set([...currentBlocked, ip])]
      : currentBlocked.filter(item => item !== ip);
    if (blocked) {
      state.unknown_stream_sessions = (state.unknown_stream_sessions || []).filter(item => item.client_ip !== ip);
    }
    refreshSubscriberSessions();
  } catch (error) {
    uiError(error?.message || error);
  }
}
function addSubscriber() {
  const payload = collectSubscriberPayload();
  payload.subscribers.push({name:'', primary_ip:'', backup_ip:'', added_at:new Date().toISOString().slice(0, 10), enabled:true, stream_ids:[]});
  state.subscribers = payload.subscribers;
  state.subscriber_filtering_enabled = payload.filtering_enabled;
  const baseline = subscriberFormBaseline;
  openSubscribersModal();
  subscriberFormBaseline = baseline;
  updateSubscribersSaveButton();
}
function removeSubscriber(index) {
  const payload = collectSubscriberPayload();
  payload.subscribers.splice(index, 1);
  state.subscribers = payload.subscribers;
  state.subscriber_filtering_enabled = payload.filtering_enabled;
  const baseline = subscriberFormBaseline;
  openSubscribersModal();
  subscriberFormBaseline = baseline;
  updateSubscribersSaveButton();
}
function updateSubscriberStreamSummary(index) {
  const row = document.querySelector(`.subscriber-row[data-index="${index}"]`);
  const summary = document.getElementById(`subscriberStreamsSummary-${index}`);
  if (!row || !summary) return;
  const streamIds = [...row.querySelectorAll('[data-stream-id]:checked')].map(input => input.dataset.streamId);
  summary.textContent = `${t('streams')} (${streamIds.length}) · ${subscriberStreamClassFromIds(streamIds)}`;
  updateSubscribersSaveButton();
}
function updateSubscriberStatus(input) {
  const label = input.closest('.subscriber-enabled');
  const text = label?.querySelector('span');
  if (text) text.textContent = input.checked ? t('enabled') : t('disabled');
  updateSubscribersSaveButton();
}
function resetSubscriberSession(name) {
  fetch('/api/reset-subscriber', {
    method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({name})
  }).then(()=>{ state.subscribers = (state.subscribers || []).map(subscriber => subscriber.name === name ? {...subscriber, session_active:false, active_sessions:0} : subscriber); refreshSubscriberSessions(); fetchState(); });
}
function saveSubscribers() {
  const payload = collectSubscriberPayload();
  const serialized = serializeSubscriberPayload(payload);
  if (serialized === subscriberFormBaseline) return;
  fetch('/api/save-subscribers', {
    method:'POST', headers:{'Content-Type':'application/json'},
    body:JSON.stringify(payload)
  }).then(()=>{
    state.subscribers=payload.subscribers;
    state.subscriber_filtering_enabled=payload.filtering_enabled;
    subscriberFormBaseline = serialized;
    updateSubscribersSaveButton();
    refreshSubscriberSessions();
    fetchState();
  });
}
function exportSubscribers() {
  const rows = [...document.querySelectorAll('.subscriber-row')];
  const cleanTxtField = value => String(value || '—').replace(/[\r\n,]+/g, ' ').trim() || '—';
  const entries = rows.map(row => {
    const value = field => row.querySelector(`[data-field="${field}"]`)?.value.trim() || '';
    const streamIds = [...row.querySelectorAll('[data-stream-id]:checked')].map(input => input.dataset.streamId);
    return {
      name: cleanTxtField(value('name')),
      ip: cleanTxtField(value('primary_ip') || value('backup_ip')),
      online: row.querySelector('.subscriber-session')?.classList.contains('active') === true,
      streamClass: subscriberStreamClassFromIds(streamIds)
    };
  });
  entries.sort((left, right) =>
    left.name.localeCompare(right.name, language, {sensitivity:'base'})
  );

  const header = language === 'ru' ? 'Имя абонента, IP адрес, Статус' :
    (language === 'hr' ? 'Pretplatnik, IP adresa, Status' : 'Subscriber, IP address, Status');
  const sectionNames = language === 'ru'
    ? {'HD':'HD ПОТОКИ', 'HD+SD':'HD + SD ПОТОКИ', 'SD':'SD ПОТОКИ', 'OTHER':'БЕЗ МЕТКИ HD/SD'}
    : language === 'hr'
      ? {'HD':'HD TOKOVI', 'HD+SD':'HD + SD TOKOVI', 'SD':'SD TOKOVI', 'OTHER':'BEZ HD/SD OZNAKE'}
      : {'HD':'HD STREAMS', 'HD+SD':'HD + SD STREAMS', 'SD':'SD STREAMS', 'OTHER':'NO HD/SD TAG'};
  const orderedClasses = ['HD', 'HD+SD', 'SD', 'OTHER'];
  const lines = [];

  orderedClasses.forEach(streamClass => {
    const group = entries.filter(entry => entry.streamClass === streamClass);
    if (!group.length) return;
    if (lines.length) lines.push('');
    lines.push(`=== ${sectionNames[streamClass]} ===`);
    lines.push(header);
    group.forEach(entry => {
      const status = entry.online
        ? (language === 'ru' ? 'онлайн' : (language === 'hr' ? 'na mreži' : 'online'))
        : (language === 'ru' ? 'офлайн' : (language === 'hr' ? 'izvan mreže' : 'offline'));
      lines.push(`${entry.name}, ${entry.ip}, ${status}`);
    });
  });

  if (!lines.length) lines.push(header);
  const blob = new Blob([lines.join('\n') + '\n'], {type:'text/plain;charset=utf-8'});
  const url = URL.createObjectURL(blob);
  const link = document.createElement('a');
  link.href = url;
  link.download = 'dvbstreamer5-subscribers.txt';
  document.body.appendChild(link);
  link.click();
  link.remove();
  URL.revokeObjectURL(url);
}
function editStream(id) {
  const stream = state.streams.find(s=>s.id===id);
  if (!stream) return;
  openStreamForm(stream);
}
function openAboutModal() {
  openModal(`
    <h2>${t('about')}</h2>
    <div class="about-list">
      <div class="about-row"><strong>${t('product')}</strong><span>DVBStreamer5</span></div>
      <div class="about-row"><strong>${t('version')}</strong><span>${state.program_version||'—'}${language === 'en' ? ' EN' : (language === 'hr' ? ' HR' : '')}</span></div>
      <div class="about-row"><strong>${t('name')}</strong><span>Лукомский Виталий</span></div>
      <div class="about-row"><strong>${t('country')}</strong><span>Беларусь, г. Борисов</span></div>
      <div class="about-row"><strong>${t('contactEmail')}</strong><a href="mailto:monkipnet@gmail.com">monkipnet@gmail.com</a></div>
      <div class="about-row about-donate"><strong>${t('donate')}</strong><div class="about-donate-content">
        <svg class="about-qr" viewBox="0 0 41 41" role="img" aria-label="${t('donateQr')}" shape-rendering="crispEdges">
          <rect width="41" height="41" fill="#fff"></rect>
          <path d="${donateQrPath}" fill="#111"></path>
        </svg>
        <div class="about-donate-wallet">
          <span class="about-donate-wallet-label">${t('donateWallet')}</span>
          <span class="about-donate-address">${donateAddress}</span>
        </div>
      </div></div>
    </div>
    <div class="modal-actions">
      <button class="button-primary" onclick="closeModal()">${t('close')}</button>
    </div>
  `);
}
// V670: separate optional Billing administration. No key in panel state,
// storage, URL or existing auth settings.
function billingText(ru,en,hr,de){return ({ru,en,hr,de})[language]||en;}
async function openBillingDiscoveryModal(){
  const label=(...a)=>billingText(...a);
  const fail=()=>label('Настройки недоступны. Войдите в панель из частной сети или через защищённый туннель.','Settings unavailable. Sign in from a private network or use a secure tunnel.','Postavke nisu dostupne. Prijavite se iz privatne mreže ili koristite sigurni tunel.','Einstellungen nicht verfügbar. Aus einem privaten Netz anmelden oder einen sicheren Tunnel nutzen.');
  try{
    const data=await fetchJson('/api/billing-admin/settings',{},5000);
    openModal('<h2>DVBStreamer5 Billing</h2><p>'+label('API только для чтения, по умолчанию отключён. Укажите IP сервера Billing или частную IPv4 подсеть CIDR. Используйте защищённую офисную сеть или HTTPS.','Read-only API, off by default. Enter the Billing server IP or a private IPv4 CIDR subnet. Use a trusted office network or HTTPS.','API samo za čitanje, zadano isključen. Unesite IP Billing poslužitelja ili privatnu IPv4 CIDR podmrežu. Koristite pouzdanu uredsku mrežu ili HTTPS.','Nur-Lese-API, standardmäßig aus. IP des Billing-Servers oder privates IPv4-CIDR-Subnetz eingeben. Vertrauenswürdiges Büronetz oder HTTPS nutzen.')+'</p>'+
      '<div class="form-grid full"><div class="form-row"><label><input id="billingEnabled" type="checkbox" '+(data.enabled?'checked':'')+'> '+label('Активировать модуль Billing','Enable Billing module','Aktiviraj modul Billing','Billing-Modul aktivieren')+'</label></div>'+
      '<div class="form-row"><label>'+label('Разрешённые IP и частные подсети','Allowed IPs and private subnets','Dopuštene IP adrese i privatne podmreže','Erlaubte IP-Adressen und private Subnetze')+'</label><input id="billingIps" maxlength="1024" value="'+escapeHtmlValue(data.allowed_ips)+'"></div>'+
      '<div class="form-row"><label>'+label('Ключ','Key','Ključ','Schlüssel')+'</label><span>'+ (data.key_configured?label('Настроен','Configured','Postavljen','Konfiguriert'):label('Не настроен','Not configured','Nije postavljen','Nicht konfiguriert'))+'</span></div>'+
      '<div class="form-row"><label>'+label('ID экземпляра','Instance ID','ID instance','Instanz-ID')+'</label><span style="overflow-wrap:anywhere">'+escapeHtmlValue(data.instance_id||'—')+'</span></div></div>'+
      '<p>'+label('Лимит: 60 запросов в минуту. Новый ключ показывается один раз.','Limit: 60 requests/minute. New key is shown once.','Ograničenje: 60 zahtjeva u minuti. Novi ključ prikazuje se jednom.','Limit: 60 Anfragen pro Minute. Neuer Schlüssel wird einmal angezeigt.')+'</p>'+
      '<div class="modal-actions"><button class="button-secondary" id="billingRotate">'+label('Создать / сменить ключ','Generate / rotate key','Generiraj / promijeni ključ','Schlüssel erzeugen / wechseln')+'</button>'+
      '<button class="button-secondary" id="billingRevoke">'+label('Отозвать ключ','Revoke key','Opozovi ključ','Schlüssel widerrufen')+'</button>'+
      '<button class="button-secondary" onclick="closeModal()">'+t('cancel')+'</button><button class="button-primary" id="billingSave">'+t('save')+'</button></div>');
    const post=async(action,body)=>{
      try{
        const result=await fetchJson('/api/billing-admin/'+action,{method:'POST',headers:{'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'},body:JSON.stringify(body||{})},5000);
        if(result.api_key)window.prompt(label('Скопируйте ключ сейчас. Повторно он не показывается.','Copy the key now. It will not be shown again.','Kopirajte ključ sada. Neće se ponovno prikazati.','Schlüssel jetzt kopieren. Er wird nicht erneut angezeigt.'),result.api_key);
        await openBillingDiscoveryModal();
      }catch(_){nativeUiAlert(fail());}
    };
    document.getElementById('billingSave').onclick=()=>{
      const enabled=document.getElementById('billingEnabled').checked;
      const allowed_ips=document.getElementById('billingIps').value;
      if(enabled&&!data.key_configured)post('activate',{allowed_ips});
      else post('save',{enabled,allowed_ips});
    };
    document.getElementById('billingRotate').onclick=()=>{if(nativeUiConfirm(label('Сменить ключ? Старый ключ перестанет работать.','Rotate key? The old key stops working.','Promijeniti ključ? Stari ključ prestaje raditi.','Schlüssel wechseln? Der alte Schlüssel wird ungültig.')))post('rotate');};
    document.getElementById('billingRevoke').onclick=()=>{if(nativeUiConfirm(label('Отозвать ключ и отключить API?','Revoke key and disable API?','Opozvati ključ i isključiti API?','Schlüssel widerrufen und API deaktivieren?')))post('revoke');};
  }catch(_){nativeUiAlert(fail());}
}
function openLoginModal() {
  openModal(`
    <h2>${t('userTitle')}</h2>
    <div class="form-grid full">
      <div class="form-row"><label>Login</label><input id="login" value="${state.login||''}" /></div>
      <div class="form-row"><label>Новый пароль</label><input id="password" type="password" placeholder="Оставьте пустым, чтобы не менять" /></div>
      <div class="form-row"><label>Имя сервера</label><input id="serverName" value="${state.server_name||''}" /></div>
      <div class="form-row"><label>Порт web-интерфейса</label><input id="httpPort" type="number" min="1" max="65535" value="${state.http_port||9000}" /></div>
      <div class="form-row full"><label>SRT для VPS/VDS</label><div class="checkbox-inline"><input id="srtVpsVdsOptimization" type="checkbox" ${state.srt_vps_vds_optimization ? 'checked' : ''} /><span>Оптимизация SRT для VPS/VDS/контейнеров</span></div><small>203.67: включает для всех SRT-входов и выходов latency 1500 ms, rcvlatency/peerlatency 1500 ms, SRT RX/TX buffers 16 MiB, FC 32768 пакетов и poll-timeout 2000 ms. Использовать на VPS/VDS с виртуальной сетью; на обычном LAN/физическом сервере оставлять выключенным.</small></div>
    </div>
    <div class="modal-actions">
      <button class="button-secondary" onclick="closeModal()">${t('cancel')}</button>
      <button class="button-primary" onclick="saveSettings()">${t('save')}</button>
    </div>
  `);
}
let pendingConfigImportPayload = null;
function configTransferText(ru, en) { return uiBiText(ru, en); }
function openConfigTransferModal() {
  pendingConfigImportPayload = null;
  openModal(`
    <h2>${configTransferText('Конфигурация', 'Configuration')}</h2>
    <div style="display:grid;gap:12px">
      <div style="padding:12px;border:1px solid rgba(255,255,255,.10);border-radius:10px;background:rgba(255,255,255,.025)">
        <strong>${configTransferText('Экспорт настроек', 'Export configuration')}</strong>
        <div style="margin:6px 0 10px;color:#9aa3b1;font-size:.78rem">${configTransferText('DVBStreamer5: полный backup с секретами. Astra/Flussonic: переносимые потоки без глобальных настроек. URL входа тоже может содержать пароли.', 'DVBStreamer5: full backup with secrets. Astra/Flussonic: portable streams without global settings. Input URLs may also contain credentials.')}</div>
        <div class="form-row"><label>${configTransferText('Формат экспорта','Export format')}</label><select id="configExportFormat"><option value="dvbstreamer5">DVBStreamer5 (backup JSON)</option><option value="astra">Cesbo Astra 5.x (JSON)</option><option value="astra44">Cesbo Astra 4.4.18x (Lua .conf)</option><option value="flussonic">Flussonic (.conf)</option></select></div>
        <button class="button-primary" onclick="exportDvbStreamerConfig()">${configTransferText('Экспортировать файл', 'Export file')}</button><div id="configExportWarnings" style="margin-top:7px;font-size:.78rem;color:#d8b46c"></div>
      </div>
      <div style="padding:12px;border:1px solid rgba(255,255,255,.10);border-radius:10px;background:rgba(255,255,255,.025)">
        <strong>${configTransferText('Импорт / миграция', 'Import / migration')}</strong>
        <div class="form-grid full" style="margin-top:10px">
          <div class="form-row"><label>${configTransferText('Формат импорта','Import format')}</label><select id="configImportFormat" onchange="configTransferFormatChanged()"><option value="dvbstreamer5">DVBStreamer5 (JSON)</option><option value="tvstreammer5">TVStreammer5 (JSON)</option><option value="astra">Cesbo Astra 5.x (JSON)</option><option value="astra44">Cesbo Astra 4.4.18x (Lua .conf)</option><option value="flussonic">Flussonic (.conf)</option></select></div>
          <div class="form-row"><label>${configTransferText('Основной файл', 'Main file')}</label><input id="configImportFile" type="file" accept=".json,application/json" onchange="configTransferFormatChanged(false)" /></div>
          <div class="form-row" id="configSubscribersRow"><label>${configTransferText('Абоненты (необязательно для старого конфига)', 'Subscribers (optional for legacy config)')}</label><input id="configSubscribersFile" type="file" accept=".json,application/json" /></div>
        </div>
        <div style="display:flex;gap:8px;flex-wrap:wrap;margin-top:10px">
          <button class="button-secondary" onclick="previewConfigImport()">${configTransferText('Проверить импорт', 'Preview import')}</button>
        </div>
        <div id="configImportPreview" style="margin-top:12px;color:#cbd5e1;font-size:.8rem"></div>
      </div>
    </div>
    <div class="modal-actions">
      <button class="button-secondary" onclick="closeModal()">${t('cancel')}</button>
      <button id="configImportApply" class="button-primary" onclick="applyConfigImport()" disabled>${configTransferText('Применить импорт', 'Apply import')}</button>
    </div>`);
}
function configTransferFormatChanged(resetFile=true) {
  pendingConfigImportPayload = null;
  const kind = document.getElementById('configImportFormat')?.value || 'dvbstreamer5';
  const external = kind === 'astra' || kind === 'astra44' || kind === 'flussonic';
  const file = document.getElementById('configImportFile');
  if (file) {
    file.accept = (kind === 'flussonic' || kind === 'astra44') ? '.conf,.lua,.txt,text/plain' : '.json,application/json';
    if (resetFile) file.value = '';
  }
  const row = document.getElementById('configSubscribersRow');
  if (row) row.style.display = external ? 'none' : '';
  const preview = document.getElementById('configImportPreview');
  if (preview) preview.textContent = '';
  const apply = document.getElementById('configImportApply');
  if (apply) apply.disabled = true;
}
async function exportDvbStreamerConfig() {
  try {
    const kind = document.getElementById('configExportFormat')?.value || 'dvbstreamer5';
    const response = await fetch('/api/config/export', {
      method:'POST', headers:{'Content-Type':'application/json'},
      body:kind === 'dvbstreamer5' ? '' : JSON.stringify({format:kind})
    });
    let text = await response.text();
    if (!response.ok) throw new Error('HTTP ' + response.status);
    let filename = 'dvbstreamer5-config-backup-' + new Date().toISOString().slice(0,10) + '.json';
    let type = 'application/json;charset=utf-8';
    let warnings = [];
    if (kind !== 'dvbstreamer5') {
      const result = JSON.parse(text);
      if (result.result !== 'ok') throw new Error(result.error || 'Export failed');
      text = result.content;
      filename = result.filename;
      type = (kind === 'flussonic' || kind === 'astra44') ? 'text/plain;charset=utf-8' : type;
      warnings = Array.isArray(result.warnings) ? result.warnings : [];
    }
    const note = document.getElementById('configExportWarnings');
    if (note) note.textContent = warnings.length
      ? configTransferText('Пропущены параметры: ', 'Unconverted settings: ') + warnings.slice(0,5).join('; ')
      : '';
    const blob = new Blob([text], {type});
    const url = URL.createObjectURL(blob);
    const link = document.createElement('a');
    link.href = url;
    link.download = filename;
    document.body.appendChild(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(url),1000);
  } catch (error) {
    uiError(error?.message || error);
  }
}
// V532: Astra 4.x/5.x exports may store names in Windows-1251. File.text()
// silently replaces bad UTF-8 with U+FFFD, permanently losing channel names.
// Decode the actual bytes strictly before creating the JSON API payload.
async function readForeignConfigText(file, sourceKind) {
  if (sourceKind !== 'astra' && sourceKind !== 'astra44' &&
      sourceKind !== 'flussonic') return file.text();
  if (file.size > 4*1024*1024)
    throw Error(configTransferText('Файл больше 4 МБ','File exceeds 4 MiB'));
  const bytes = await file.arrayBuffer();
  try {
    return new TextDecoder('utf-8', {fatal:true}).decode(bytes);
  } catch (_utf8Error) {
    // Fatal UTF-8 is necessary: do not reinterpret valid UTF-8 as CP1251.
    return new TextDecoder('windows-1251', {fatal:true}).decode(bytes);
  }
}
async function previewConfigImport(sourceKind) {
  sourceKind = sourceKind || document.getElementById('configImportFormat')?.value || 'dvbstreamer5';
  const mainFile = document.getElementById('configImportFile')?.files?.[0];
  const subscriberFile = (sourceKind === 'astra' || sourceKind === 'astra44' || sourceKind === 'flussonic') ? null : document.getElementById('configSubscribersFile')?.files?.[0];
  const preview = document.getElementById('configImportPreview');
  const applyButton = document.getElementById('configImportApply');
  pendingConfigImportPayload = null;
  if (applyButton) applyButton.disabled = true;
  if (!mainFile) {
    if (preview) preview.textContent = configTransferText('Выберите основной JSON.', 'Select the main JSON file.');
    return;
  }
  try {
    const payload = {
      action:'preview', source_kind:sourceKind,
      filename:mainFile.name, content:await readForeignConfigText(mainFile, sourceKind)
    };
    if (subscriberFile) {
      payload.subscribers_filename = subscriberFile.name;
      payload.subscribers_content = await subscriberFile.text();
    }
    const response = await fetch('/api/config/import', {
      method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(payload)
    });
    const data = await response.json();
    if (!response.ok || data.result !== 'ok') throw new Error(data.error || `HTTP ${response.status}`);
    pendingConfigImportPayload = payload;
    const access = data.access_preserved
      ? configTransferText('Доступ к текущей панели будет сохранён.', 'Current panel access will be preserved.')
      : configTransferText('Backup может восстановить login/password/httpPort.', 'The backup may restore login/password/httpPort.');
    const subscribers = data.subscribers_present
      ? `${data.subscribers}`
      : configTransferText('не изменяются', 'unchanged');
    if (preview) preview.innerHTML = `
      <div><strong>${escapeHtmlValue(data.source || '')}</strong></div>
      <div>${configTransferText('Потоки', 'Streams')}: <b>${Number(data.streams||0)}</b> · OUT: <b>${Number(data.outputs||0)}</b> · CAM: <b>${Number(data.cam_clients||0)}</b> · MPTS: <b>${Number(data.mpts_outputs||0)}</b></div>
      <div>${configTransferText('Абоненты', 'Subscribers')}: <b>${escapeHtmlValue(subscribers)}</b></div>
      ${(sourceKind === 'astra' || sourceKind === 'astra44' || sourceKind === 'flussonic') ? `<div>${configTransferText('Новые плитки','New tiles')}: <b>${Number(data.new_streams || 0)}</b> · ${configTransferText('Дубликаты','Duplicates')}: <b>${Number(data.duplicates || 0)}</b> · ${configTransferText('Пропущены','Skipped')}: <b>${Number(data.ignored || 0)}</b></div>` : ''}
      ${(Array.isArray(data.warnings) && data.warnings.length) ? `<div style="margin-top:5px;color:#e4b672">${data.warnings.slice(0,6).map(w => escapeHtmlValue(w)).join('; ')}</div>` : ''}
      <div style="margin-top:6px;color:#9fd3ff">${escapeHtmlValue(access)}</div>`;
    if (applyButton) applyButton.disabled = false;
  } catch (error) {
    if (preview) preview.textContent = configTransferText('Ошибка: ', 'Error: ') + (error?.message || error);
  }
}
async function applyConfigImport() {
  if (!pendingConfigImportPayload) return;
  const message = configTransferText(
    (pendingConfigImportPayload.source_kind === 'astra' || pendingConfigImportPayload.source_kind === 'astra44' || pendingConfigImportPayload.source_kind === 'flussonic')
      ? 'Добавить новые плитки без запуска? Действующие потоки не будут заменены.'
      : 'Применить импорт? Активные потоки с изменённой конфигурацией будут перезапущены.',
    (pendingConfigImportPayload.source_kind === 'astra' || pendingConfigImportPayload.source_kind === 'astra44' || pendingConfigImportPayload.source_kind === 'flussonic')
      ? 'Add new paused tiles? Active streams will not be replaced.'
      : 'Apply import? Active streams with changed configuration will be restarted.'
  );
  if (!confirm(message)) return;
  const applyButton = document.getElementById('configImportApply');
  if (applyButton) applyButton.disabled = true;
  try {
    const payload = {...pendingConfigImportPayload, action:'apply'};
    const response = await fetch('/api/config/import', {
      method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(payload)
    });
    const data = await response.json();
    if (!response.ok || data.result !== 'ok' || !data.applied) throw new Error(data.error || `HTTP ${response.status}`);
    alert(configTransferText('Конфигурация импортирована.', 'Configuration imported.'));
    const targetPort = Number(data.target_http_port || 0);
    if (targetPort > 0 && targetPort !== Number(window.location.port || (window.location.protocol === 'https:' ? 443 : 80))) {
      const next = new URL(window.location.href);
      next.port = String(targetPort);
      window.location.href = next.toString();
      return;
    }
    closeModal();
    await fetchState();
  } catch (error) {
    uiError(error?.message || error);
    if (applyButton) applyButton.disabled = false;
  }
}

function openTelegramModal() {
  openModal(`
    <h2>Telegram API</h2>
    <div class="form-grid full">
      <div class="form-row"><label>Token</label><input id="telegramToken" value="${state.telegram_token||''}" /></div>
      <div class="form-row"><label>Chat ID</label><input id="telegramChatId" value="${state.telegram_chat_id||''}" /></div>
    </div>
    <div class="modal-actions">
      <button class="button-secondary" onclick="closeModal()">Отмена</button>
      <button class="button-primary" onclick="saveSettings()">Сохранить</button>
    </div>
  `);
}
function satEscape(value) {
  return String(value ?? '').replace(/[&<>"']/g, char => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[char]));
}
function camClientsForUi() {
  const live = Array.isArray(caManagerState?.clients) ? caManagerState.clients : [];
  return live.length ? live : (Array.isArray(state.cam_clients) ? state.cam_clients.map(client => ({...client, ...parseCamBackendConfig(client)})) : []);
}
function parseCamBackendConfig(client={}) {
  const raw = client.backend_config;
  if (raw && typeof raw === 'object') return raw;
  if (typeof raw === 'string' && raw.trim()) {
    try { return JSON.parse(raw); } catch (_) { return {}; }
  }
  return {};
}
function camClientSummary(id) {
  const wanted = String(id || '');
  const client = camClientsForUi().find(item => String(item.id || '') === wanted);
  if (!client) return '';
  const config = parseCamBackendConfig(client);
  const endpoint = client.backend_id==='biss1' ? 'BISS-1 / local key' :
    client.backend_id==='biss2' ? 'BISS-2 / DVB-CISSA' :
    (client.endpoint || ((client.host || config.host) ? `${client.host || config.host}:${client.port || config.port || 0}` : 'not configured'));
  const slots = `${Number(client.services_used||0)}/${Number(client.max_services||10)}`;
  return `${client.name || client.id} / ${endpoint} / ${client.backend_id || 'newcamd'} / ${slots}`;
}
function caStreamStatusText(stream) {
  if(Number.isInteger(stream?.hardware_ci_device)&&stream.hardware_ci_device>=0){const ci=stream.hardware_ci||{};return 'Hardware CI ca'+Number(ci.device??stream.hardware_ci_device)+' slot '+Number(ci.slot??stream.hardware_ci_slot??0)+' / '+String(ci.cam_assignment||stream.hardware_ci_assignment||'inherit')+' / CAID '+(Array.isArray(ci.cam_information?.caids)?ci.cam_information.caids.map(x=>Number(x).toString(16).padStart(4,'0')).join(', '):'—')+' / '+(ci.status||'offline')+' / clear='+Number(ci.clear_packets||0)+' scrambled='+Number(ci.scrambled_packets||0);}
  const ca = stream?.ca || {};
  if (stream?.ci_plus_input === true) {
    return 'CI+ / VDR streamdev / external CAM';
  }
  if (!stream?.conditional_access_client) return 'FTA / no CAM';
  if (!ca.managed) return camClientSummary(stream.conditional_access_client) || 'CAM client configured / slot free';
  const client = ca.client_name || ca.client_display_name || ca.client || stream.conditional_access_client;
  const backendId = String(ca.backend_id || ca.backend?.backend_id || 'newcamd');
  const backendState = String(ca.backend?.status || ca.status || '');
  const stateText = ca.active ? 'active' : 'reserved';
  return `${client} / backend ${backendId}${backendState?` / ${backendState}`:''} / ${stateText}`;
}
function applyCaManagerSnapshot(snapshot) {
  const backend = snapshot?.ca_backend;
  // Old servers can report only passthrough while busy. Never replace an
  // authoritative inventory with that incomplete response.
  if (Array.isArray(backend?.backends) && (!backend.busy || backend.backends_cached === true)) {
    lastCaBackendInventory = backend.backends;
  }
  caManagerState = snapshot;
  caManagerRefreshFailed = false;
}
async function loadCaManager() {
  try {
    applyCaManagerSnapshot(await fetchJson('/api/ca-manager', {cache:'no-store'}, 10000));
  } catch (_) {
    caManagerRefreshFailed = true;
  }
  return caManagerState;
}
function caBackendUiText(ru,en,hr,de) {
  return ({ru,en,hr,de})[language] || en;
}
function caBackendOptions(selected='newcamd') {
  const current = String(selected || 'newcamd');
  const backends = lastCaBackendInventory || [];
  const inventoryKnown = lastCaBackendInventory !== null;
  const uncertain = !inventoryKnown || caManagerRefreshFailed || (caManagerState?.ca_backend?.busy && !caManagerState?.ca_backend?.backends_cached);
  const options = backends.map(item => {
    const id = String(item.id || '');
    if (!id || id === 'passthrough') return '';
    const label = String(item.display_name || id);
    const suffix = item.usable === false ? caBackendUiText(' / ошибка загрузки',' / load error',' / pogreška učitavanja',' / Ladefehler') : ' / plugin';
    return `<option value="${satEscape(id)}" ${id===current?'selected':''}>${satEscape(label + suffix)}</option>`;
  }).filter(Boolean);
  if (!backends.some(item => String(item.id || '') === current)) {
    const suffix = uncertain
      ? caBackendUiText(' / статус неизвестен',' / status unknown',' / nepoznat status',' / Status unbekannt')
      : caBackendUiText(' / не загружен',' / not loaded',' / nije učitan',' / nicht geladen');
    options.push(`<option value="${satEscape(current)}" selected>${satEscape(current + suffix)}</option>`);
  }
  return options.join('');
}
function camClientOptions(selected='') {
  const current = String(selected || '');
  const options = [`<option value="" ${(!current || current==='auto')?'selected':''}>Do not use CAM / FTA</option>`];
  camClientsForUi().forEach(client => {
    const id = String(client.id || '');
    if (!id) return;
    options.push(`<option value="${satEscape(id)}" ${id===current?'selected':''}>${satEscape(camClientSummary(id) || id)}</option>`);
  });
  if (current && current !== 'auto' && !camClientsForUi().some(client => String(client.id || '') === current)) {
    options.push(`<option value="${satEscape(current)}" selected>${satEscape(current)} / missing</option>`);
  }
  return options.join('');
}
function renderCamClients() {
  const list = document.getElementById('satCamClients');
  const select = document.getElementById('satCamClientSelect');
  const clients = camClientsForUi();
  if (list) {
    list.innerHTML = clients.length ? clients.map(client => {
      const id = String(client.id || '');
      const status = String(client.status || (client.endpoint ? 'CONFIGURED' : 'NOT_CONFIGURED'));
      return `<div class="cam-row"><span class="cam-name">${satEscape(client.name || id)}</span><span class="cam-device">${satEscape(camClientSummary(id) || id)}</span><span class="cam-state ${status==='CONFIGURED'?'card':'warn'}">${satEscape(status)}</span></div>`;
    }).join('') : '<div class="cam-empty">No CAM clients configured.</div>';
  }
  if (select) {
    const previous = select.value || '';
    select.innerHTML = camClientOptions(previous);
    select.value = previous === 'auto' ? '' : previous;
  }
}
async function loadCamClients() {
  await loadCaManager();
  camClientsLoaded = true;
  renderCamClients();
  return caManagerState;
}
async function refreshCamClients() {
  const button = document.getElementById('satCamRefresh');
  if (button) button.disabled = true;
  await loadCamClients();
  if (button) button.disabled = false;
}
function nextNewcamdIndex() {
  const used = new Set([...document.querySelectorAll('.newcamd-row [data-cam-field="id"]')].map(input => String(input.value || '')));
  let index = document.querySelectorAll('.newcamd-row').length + 1;
  while (used.has(`newcamd-${index}`)) index += 1;
  return index;
}
function defaultNewcamdClient(index=1) {
  return {id:`newcamd-${index}`, name:`OSCam ${index}`, backend_id:'newcamd', max_services:10, backend_config:{host:'127.0.0.1', port:15000, user:'user', pass:'pass', des:'0102030405060708091011121314'}};
}
function newcamdSettingsClients() {
  const configured = camEditorClients;
  return configured.length ? configured : [defaultNewcamdClient(1)];
}
function newcamdRowHtml(client={}, index=0) {
  const cfg = parseCamBackendConfig(client);
  return `<div class="newcamd-row" data-index="${index}">
    <div class="form-row"><label>ID</label><input data-cam-field="id" value="${satEscape(client.id || '')}" /></div>
    <div class="form-row"><label>Name</label><input data-cam-field="name" value="${satEscape(client.name || client.id || '')}" /></div>
    <div data-camd-field style="display:${(client.backend_id==='biss1'||client.backend_id==='biss2')?'none':''}" class="form-row"><label>OSCam host</label><input data-cam-field="host" value="${satEscape(cfg.host || client.host || '127.0.0.1')}" /></div>
    <div data-camd-field style="display:${(client.backend_id==='biss1'||client.backend_id==='biss2')?'none':''}" class="form-row"><label>Port</label><input data-cam-field="port" type="number" min="1" max="65535" value="${Number(cfg.port || client.port || 15000)}" /></div>
    <div data-camd-field style="display:${(client.backend_id==='biss1'||client.backend_id==='biss2')?'none':''}" class="form-row"><label>User</label><input data-cam-field="user" autocomplete="off" value="${satEscape(cfg.user ?? client.user ?? '')}" /></div>
    <div data-camd-field style="display:${(client.backend_id==='biss1'||client.backend_id==='biss2')?'none':''}" class="form-row"><label>Password</label><input data-cam-field="pass" type="password" autocomplete="new-password" value="${satEscape(cfg.pass ?? client.pass ?? '')}" /></div>
    <div data-camd-field style="display:${(client.backend_id==='biss1'||client.backend_id==='biss2')?'none':''}" class="form-row full"><label>DES key</label><input data-cam-field="des" value="${satEscape(cfg.des || client.des || '0102030405060708091011121314')}" /></div>
    <div class="form-row" data-tsdecrypt-field style="display:${client.backend_id==='tsdecrypt'?'':'none'}"><label>CAMD protocol (TSDecrypt)</label><select data-cam-field="protocol"><option value="NEWCAMD" ${(cfg.protocol || 'NEWCAMD').toUpperCase()==='NEWCAMD'?'selected':''}>Newcamd</option><option value="CS378X" ${String(cfg.protocol || '').toUpperCase()==='CS378X'?'selected':''}>CS378x</option></select></div>
    <div class="form-row" data-tsdecrypt-field style="display:${client.backend_id==='tsdecrypt'?'':'none'}"><label>CAID (TSDecrypt)</label><input data-cam-field="caid" maxlength="4" placeholder="098D" value="${satEscape(cfg.caid || '098D')}" /></div>
    <div class="form-row" data-tsdecrypt-field style="display:${client.backend_id==='tsdecrypt'?'':'none'}"><label>ECM PID (TSDecrypt, 0 = auto)</label><input data-cam-field="ecm_pid" type="number" min="0" max="8190" value="${Number(cfg.ecm_pid || 0)}" /></div>
    <div class="form-row full" data-tsdecrypt-field style="display:${client.backend_id==='tsdecrypt'?'':'none'}"><small class="field-help">TSDecrypt: optional experimental CA engine. Select this backend on a dedicated CAM client, then select that client in a DVB tile. Default remains Newcamd. Dual ECM is not implemented.</small></div>
    <div class="form-row full" data-biss-field style="display:${client.backend_id==='biss1'?'':'none'}"><label ${subtitleUiTriAttrs('Ключ BISS-1','BISS-1 key','BISS-1 ključ')}>${subtitleUiTriText('Ключ BISS-1','BISS-1 key','BISS-1 ključ')}</label><input data-cam-field="biss_key" type="password" maxlength="32" autocomplete="new-password" placeholder="12 or 16 hexadecimal characters" value="" /><small class="field-help" ${subtitleUiTriAttrs('BISS-1: разрешённый ключ 12/16 HEX. Пустое поле сохраняет прежний.','BISS-1: authorized 12/16-hex key. Leave blank to keep existing.','BISS-1: dopušteni ključ 12/16 HEX. Prazno zadržava postojeći.')}>${subtitleUiTriText('BISS-1: разрешённый ключ 12/16 HEX. Пустое поле сохраняет прежний.','BISS-1: authorized 12/16-hex key. Leave blank to keep existing.','BISS-1: dopušteni ključ 12/16 HEX. Prazno zadržava postojeći.')}</small></div>
    <div class="form-row" data-biss2-field style="display:${client.backend_id==='biss2'?'':'none'}"><label ${subtitleUiTriAttrs('Режим BISS-2','BISS-2 mode','BISS-2 način')}>${subtitleUiTriText('Режим BISS-2','BISS-2 mode','BISS-2 način')}</label><select data-cam-field="biss2_mode" onchange="updateBiss2RowMode(this.closest('.newcamd-row'))"><option value="biss2-1" ${cfg.mode!=='biss2-e'?'selected':''}>Mode 1 (SW)</option><option value="biss2-e" ${cfg.mode==='biss2-e'?'selected':''}>Mode E (ESW + ID)</option></select></div>
    <div class="form-row full" data-biss2-field data-biss2-mode1 style="display:${client.backend_id==='biss2'&&cfg.mode!=='biss2-e'?'':'none'}"><label ${subtitleUiTriAttrs('Сеансовый ключ BISS2 (SW)','BISS2 session word (SW)','BISS2 ključ (SW)')}>${subtitleUiTriText('Сеансовый ключ BISS2 (SW)','BISS2 session word (SW)','BISS2 ključ (SW)')}</label><input data-cam-field="biss2_key" type="password" maxlength="64" autocomplete="new-password" placeholder="32 HEX characters" value="" /><small class="field-help" ${subtitleUiTriAttrs('Режим 1: 128-битный SW (32 HEX), пустое поле сохраняет прежний.','Mode 1: 128-bit SW (32 HEX); blank retains previous.','Način 1: 128-bitni SW (32 HEX); prazno zadržava prethodni.')}>${subtitleUiTriText('Режим 1: 128-битный SW (32 HEX), пустое поле сохраняет прежний.','Mode 1: 128-bit SW (32 HEX); blank retains previous.','Način 1: 128-bitni SW (32 HEX); prazno zadržava prethodni.')}</small></div>
    <div class="form-row full" data-biss2-field data-biss2-mode-e style="display:${client.backend_id==='biss2'&&cfg.mode==='biss2-e'?'':'none'}"><label ${subtitleUiTriAttrs('Шифрованное сеансовое слово ESW','Encrypted Session Word (ESW)','Šifrirana sesijska riječ (ESW)')}>${subtitleUiTriText('Шифрованное сеансовое слово ESW','Encrypted Session Word (ESW)','Šifrirana sesijska riječ (ESW)')}</label><input data-cam-field="biss2_esw" type="password" maxlength="64" autocomplete="new-password" placeholder="32 HEX characters" value="" /></div>
    <div class="form-row full" data-biss2-field data-biss2-mode-e style="display:${client.backend_id==='biss2'&&cfg.mode==='biss2-e'?'':'none'}"><label ${subtitleUiTriAttrs('Injected ID получателя','Receiver injected ID','Umetnuti ID primatelja')}>${subtitleUiTriText('Injected ID получателя','Receiver injected ID','Umetnuti ID primatelja')}</label><input data-cam-field="biss2_id" type="password" maxlength="64" autocomplete="new-password" placeholder="32 HEX characters" value="" /><small class="field-help" ${subtitleUiTriAttrs('Режим E: ESW + ID по 32 HEX. BISS-CA (ECM/EMM) не поддерживается.','Mode E: ESW + injected ID, 32 HEX each. BISS-CA is not supported.','Način E: ESW + ID, po 32 HEX. BISS-CA nije podržan.')}>${subtitleUiTriText('Режим E: ESW + ID по 32 HEX. BISS-CA (ECM/EMM) не поддерживается.','Mode E: ESW + injected ID, 32 HEX each. BISS-CA is not supported.','Način E: ESW + ID, po 32 HEX. BISS-CA nije podržan.')}</small></div>
    <div class="form-row"><label>Max channels</label><input data-cam-field="max_services" type="number" min="1" max="64" value="${Number(client.max_services || 10)}" /></div>
    <div class="form-row"><label>Backend</label><select data-cam-field="backend_id" onchange="updateCamRowBackend(this.closest('.newcamd-row'))">${caBackendOptions(client.backend_id || 'newcamd')}</select></div>
    <div class="form-row"><label>&nbsp;</label><button class="button-secondary" type="button" onclick="removeNewcamdRow(this)">Remove</button></div>
  </div>`;
}
function updateCamRowBackend(row) {
  if (!row) return;
  const backend = row.querySelector('[data-cam-field="backend_id"]')?.value || 'newcamd';
  row.querySelectorAll('[data-tsdecrypt-field]').forEach(item => {
    item.style.display = backend === 'tsdecrypt' ? '' : 'none';
  });
  row.querySelectorAll('[data-camd-field]').forEach(item => {
    item.style.display = (backend === 'biss1' || backend === 'biss2') ? 'none' : '';
  });
  row.querySelectorAll('[data-biss-field]').forEach(item => {
    item.style.display = backend === 'biss1' ? '' : 'none';
  });
  updateBiss2RowMode(row);
}
function updateBiss2RowMode(row) {
  if (!row) return;
  const backend = row.querySelector('[data-cam-field="backend_id"]')?.value || 'newcamd';
  const mode = row.querySelector('[data-cam-field="biss2_mode"]')?.value || 'biss2-1';
  row.querySelectorAll('[data-biss2-field]').forEach(item => {
    const matching = !item.hasAttribute('data-biss2-mode1') && !item.hasAttribute('data-biss2-mode-e') ||
      (item.hasAttribute('data-biss2-mode1') && mode === 'biss2-1') ||
      (item.hasAttribute('data-biss2-mode-e') && mode === 'biss2-e');
    item.style.display = backend === 'biss2' && matching ? '' : 'none';
  });
}
function addNewcamdRow(client=null) {
  const rows = document.getElementById('newcamdRows');
  if (!rows) return;
  const index = client ? rows.querySelectorAll('.newcamd-row').length + 1 : nextNewcamdIndex();
  rows.insertAdjacentHTML('beforeend', newcamdRowHtml(client || defaultNewcamdClient(index), index));
}
function removeNewcamdRow(button) {
  button?.closest('.newcamd-row')?.remove();
}
function collectNewcamdClients() {
  return [...document.querySelectorAll('.newcamd-row')].map((row, index) => {
    const value = field => row.querySelector(`[data-cam-field="${field}"]`)?.value || '';
    const id = value('id') || `newcamd-${index+1}`;
    const backendId = value('backend_id') || 'newcamd';
    const previous = camEditorClients
      .find(client => String(client.id) === id && client.backend_id === 'biss1');
    const previousKey = previous ? parseCamBackendConfig(previous).key || '' : '';
    const key = value('biss_key').trim() || previousKey;
    const previousBiss2 = camEditorClients
      .find(client => String(client.id) === id && client.backend_id === 'biss2');
    const previousBiss2Config = previousBiss2 ? parseCamBackendConfig(previousBiss2) : {};
    const mode2 = value('biss2_mode') || 'biss2-1';
    const sw2 = value('biss2_key').trim() || previousBiss2Config.key || '';
    const esw2 = value('biss2_esw').trim() || previousBiss2Config.esw || '';
    const id2 = value('biss2_id').trim() || previousBiss2Config.injected_id || '';
    return {
      id,
      name: value('name') || id,
      max_services: Math.max(1, Math.min(64, Number(value('max_services') || 10))),
      backend_id: backendId,
      backend_config: backendId === 'biss1'
        ? {mode:'biss1', key}
        : backendId === 'biss2'
        ? {mode:mode2, ...(mode2 === 'biss2-e' ? {esw:esw2, injected_id:id2} : {key:sw2})}
        : {host:value('host') || '127.0.0.1', port:Number(value('port') || 15000), user:value('user'), pass:value('pass'), des:value('des') || '0102030405060708091011121314', protocol:value('protocol') || 'NEWCAMD', caid:value('caid') || '098D', ecm_pid:Number(value('ecm_pid') || 0)}
    };
  }).filter(client => client.id);
}
async function saveNewcamdSettings() {
  if (!camEditorLoaded || camEditorLoading || !document.getElementById('newcamdRows')) {
    uiError(caBackendUiText('Сначала загрузите сохранённые настройки CAM.','Load saved CAM settings first.','Prvo učitajte spremljene CAM postavke.','Zuerst gespeicherte CAM-Einstellungen laden.'));
    return;
  }
  const clients = collectNewcamdClients();
  if (clients.some(client => client.backend_id === 'biss2' &&
      ((client.backend_config.mode === 'biss2-1' &&
        !/^[0-9a-fA-F]{32}$/.test(client.backend_config.key || '')) ||
       (client.backend_config.mode === 'biss2-e' &&
        (!/^[0-9a-fA-F]{32}$/.test(client.backend_config.esw || '') ||
         !/^[0-9a-fA-F]{32}$/.test(client.backend_config.injected_id || ''))) ||
       !['biss2-1','biss2-e'].includes(client.backend_config.mode)))) {
    uiError(subtitleUiTriText('BISS-2: требуется 32 HEX для SW либо ESW и Injected ID.',
      'BISS-2: provide 32 HEX digits for SW, or ESW and receiver ID.',
      'BISS-2: potrebno je 32 HEX za SW ili ESW i ID primatelja.'));
    return;
  }
  if (clients.some(client => client.backend_id === 'biss1' &&
      !/^(?:[0-9a-fA-F]{12}|[0-9a-fA-F]{16})$/.test(client.backend_config.key))) {
    uiError(subtitleUiTriText('BISS-1: введите корректный HEX-ключ (12 или 16 символов).','BISS-1: enter a valid 12- or 16-digit hexadecimal key.','BISS-1: unesite valjan HEX ključ (12 ili 16 znakova).'));
    return;
  }
  try {
    const data = await fetchJson('/api/cam-client-settings', {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({clients})}, 15000);
    if (data.result !== 'ok') throw new Error(data.error==='invalid_cam_settings' ? caBackendUiText('Проверьте ID, логин, пароль, порт, ключ и остальные параметры CAM.','Check CAM ID, username, password, port, key and other settings.','Provjerite CAM ID, korisnika, lozinku, port, ključ i ostale postavke.','CAM-ID, Benutzer, Passwort, Port, Schlüssel und weitere Einstellungen prüfen.') : (data.error || 'Failed to save CAM clients'));
    applyCaManagerSnapshot(data);
    camEditorLoaded = false;
    camEditorClients = [];
    closeModal();
    fetchState();
    if(data.oscam_sync_ok === false) uiError(caBackendUiText('Настройки сохранены, но синхронизация OSCam-mini не удалась. Проверьте журнал.','Settings saved, but OSCam-mini synchronization failed. Check the log.','Postavke su spremljene, ali sinkronizacija OSCam-mini nije uspjela. Provjerite zapisnik.','Einstellungen gespeichert, aber OSCam-mini-Synchronisierung fehlgeschlagen. Protokoll prüfen.'));
    else window.alert(caBackendUiText('Настройки сохранены. Новые подключения используют новые параметры. Для применения к уже работающим плиткам перезапустите только эти плитки.','Settings saved. New connections use the new settings. Restart affected running tiles to apply changes.','Postavke su spremljene. Nove veze koriste nove postavke. Ponovno pokrenite zahvaćene aktivne pločice.','Einstellungen gespeichert. Neue Verbindungen verwenden die neuen Werte. Betroffene laufende Kacheln neu starten.'));
  } catch (error) {
    uiError(error?.message || error);
  }
}
function renderNewcamdRows(clients) {
  const rows = document.getElementById('newcamdRows');
  if (!rows) return;
  rows.innerHTML = clients.map((client,index)=>newcamdRowHtml(client,index)).join('');
}
async function openNewcamdModal() {
  if (camEditorLoading) return;
  camEditorLoading = true;
  camEditorLoaded = false;
  camEditorClients = [];
  try {
    const saved = await fetchJson('/api/cam-client-settings', {cache:'no-store'}, 15000);
    if(saved.result !== 'ok' || !Array.isArray(saved.cam_clients) ||
       !saved.cam_clients.every(c => c && typeof c.id === 'string' && c.id.length > 0))
      throw new Error('invalid CAM settings snapshot');
    camEditorClients = saved.cam_clients;
    camEditorLoaded = true;
  } catch (_) {
    uiError(caBackendUiText('Не удалось загрузить сохранённые настройки CAM. Изменения не сохранены.','Could not load saved CAM settings. No changes saved.','Nije moguće učitati spremljene CAM postavke. Promjene nisu spremljene.','Gespeicherte CAM-Einstellungen konnten nicht geladen werden. Keine Änderungen gespeichert.'));
    return;
  } finally {
    camEditorLoading = false;
  }
  const clients = newcamdSettingsClients();
  openModal(`
    <h2>CAM clients / Newcamd / TSDecrypt / BISS-1 / BISS-2</h2>
    <div class="cam-empty" id="newcamdSettingsStatus">Create a CAM client for Newcamd, TSDecrypt, or an authorized BISS-1/BISS-2 key, then select it in a DVB tile.</div>
    <div id="newcamdRows" class="form-grid full">${clients.map((client,index)=>newcamdRowHtml(client,index)).join('')}</div>
    <div class="modal-actions">
      <button class="button-secondary" type="button" onclick="addNewcamdRow()">Add CAM client</button>
      <button class="button-secondary" onclick="closeModal()">Cancel</button>
      <button class="button-primary" onclick="saveNewcamdSettings()">Save</button>
    </div>
  `);
  loadCaManager().then(snapshot => {
    const status = document.getElementById('newcamdSettingsStatus');
    if (status) status.textContent = caManagerRefreshFailed
      ? caBackendUiText('Не удалось обновить список модулей.','Could not refresh the backend list.','Popis modula nije moguće osvježiti.','Modulliste konnte nicht aktualisiert werden.')
      : `${(snapshot.clients || []).length} CAM client(s) configured. Use Add CAM client for another OSCam/Newcamd server.`;
    document.querySelectorAll('.newcamd-row').forEach(row => {
      const select = row.querySelector('[data-cam-field="backend_id"]');
      if (!select) return;
      const selected = select.value || 'newcamd';
      select.innerHTML = caBackendOptions(selected);
      select.value = selected;
      updateCamRowBackend(row);
    });
  }).catch(error => {
    const status = document.getElementById('newcamdSettingsStatus');
    if (status) status.textContent = error?.message || 'CAM manager refresh failed';
  });
}
function externalDvbOwnerLabel(item) {
  if (!item || item.external_in_use !== true) return '';
  const holders = Array.isArray(item.external_processes) ?
    item.external_processes.filter(owner => owner && owner.writer === true) : [];
  const names = holders.slice(0, 2).map(owner =>
    String(owner.name || 'process') + ' (PID ' + Number(owner.pid || 0) + ')');
  return uiBiText('занят другой программой', 'used by external program') +
    (names.length ? ': ' + names.join(', ') : '');
}
function refreshSatelliteFrontendOptions(preferredFrontend=null) {
  const adapterSelect = document.getElementById('satAdapter');
  const frontendSelect = document.getElementById('satFrontend');
  if (!adapterSelect || !frontendSelect) return;
  const adapter = Number(adapterSelect.value || 0);
  const frontends = dvbAdapters
    .filter(item => Number(item.adapter) === adapter && dvbFrontendSupportsReception(item))
    .sort((a,b) => Number(a.frontend) - Number(b.frontend));
  const previous = preferredFrontend === null ? Number(frontendSelect.value || 0) : Number(preferredFrontend);
  if (!frontends.length) {
    frontendSelect.innerHTML = '<option value="0">Frontend 0</option>';
    frontendSelect.value = '0';
    return;
  }
  frontendSelect.innerHTML = frontends.map(item => {
    const f = Number(item.frontend || 0);
    const device = String(item.device || `/dev/dvb/adapter${adapter}/frontend${f}`);
    const consumers = Number(item.consumers || 0);
    const configured = Number(item.configured_streams || 0);
    const ondemand = Number(item.ondemand_streams || 0);
    const inUse = item.in_use === true || configured > 0 || consumers > 0;
    const freq = Number(item.frequency_khz || 0);
    const external = item.external_in_use === true;
    const externalText = external ? ' · ' + satEscape(externalDvbOwnerLabel(item)) : '';
    const liveFrontend = item.frontend_active === true ||
      item.usage_state === 'active';
    const tune = consumers > 0
      ? ` · SHARED ${consumers}${freq ? ` · ${(freq/1000).toFixed(0)} MHz ${satEscape(String(item.polarity||''))}` : ''}${externalText}`
      : (external ? externalText :
        (liveFrontend ? ` · ${uiBiText('используется DVBStreamer5','used by DVBStreamer5')}`
        : (configured > 0
          ? ` · ${uiBiText('назначен','assigned')}${ondemand ? ` · OnDemand ${ondemand}` : ''}`
          : ` · ${uiBiText('свободен','free')}`)));
    const mode = Number(item.driver_mode ?? -1);
    return `<option value="${f}">Frontend ${f}${mode >= 0 ? ` · Mode ${mode}` : ''}${tune} · ${satEscape(device)}</option>`;
  }).join('');
  const selected = frontends.some(item => Number(item.frontend) === previous)
    ? previous : Number(frontends[0].frontend || 0);
  frontendSelect.value = String(selected);
  applyTbsDriverModeUi();
}

function selectedDvbFrontend() {
  const adapter = Number(document.getElementById('satAdapter')?.value || 0);
  const frontend = Number(document.getElementById('satFrontend')?.value || 0);
  return dvbAdapters.find(item => Number(item.adapter) === adapter && Number(item.frontend) === frontend) || null;
}
function applySelectedDvbFrontendTuneToForm() {
  const item = selectedDvbFrontend();
  const configured = Number(item?.configured_streams || 0);
  const consumers = Number(item?.consumers || 0);
  // External owners provide no DVBStreamer5-owned tune to copy into the form.
  if (!item || (configured <= 0 && consumers <= 0)) return false;
  if (item.delivery_system && (item.delivery_system.startsWith('dvb-t') !== dvbReceptionIsTerrestrial())) return false;
  const setValue = (id, value) => {
    const input = document.getElementById(id);
    if (input && value !== undefined && value !== null && value !== '') input.value = String(value);
  };
  const frequencyKHz = Number(item.frequency_khz || 0);
  const lof1KHz = Number(item.lnb_lof1_khz || 0);
  const lof2KHz = Number(item.lnb_lof2_khz || 0);
  const slofKHz = Number(item.lnb_slof_khz || 0);
  if (frequencyKHz > 0) setValue('satFrequency', frequencyKHz / 1000);
  if (Number(item.symbol_rate || 0) > 0) setValue('satSymbolRate', Number(item.symbol_rate));
  setValue('satPolarity', item.polarity || 'H');
  setValue('satDeliverySystem', item.delivery_system || 'dvb-s2');
  if (Number(item.bandwidth_hz || 0)>0) setValue('satBandwidth', item.bandwidth_hz);
  setValue('satModulation', item.modulation || 'auto');
  setValue('satFec', item.fec || 'auto');
  setValue('satDiseqc', Number(item.diseqc_source ?? -1));
  setValue('satStreamId', Number(item.stream_id ?? -1));
  if (lof1KHz > 0) setValue('satLof1', lof1KHz / 1000);
  if (lof2KHz > 0) setValue('satLof2', lof2KHz / 1000);
  if (slofKHz > 0) setValue('satSlof', slofKHz / 1000);
  setValue('satUnicableMode', item.unicable_mode || 'none');
  setValue('satUnicableUserBand', Number(item.unicable_user_band ?? 0));
  const ubKHz = Number(item.unicable_frequency_khz || 0);
  if (ubKHz > 0) setValue('satUnicableFrequency', ubKHz / 1000);
  setValue('satUnicablePosition', Number(item.unicable_position ?? 0));
  setValue('satUnicablePin', Number(item.unicable_pin ?? -1));
  applyTbsDriverModeUi();
  return true;
}
function updateSatelliteDeviceInfo(prefix=null) {
  const info = document.getElementById('satDeviceInfo');
  if (!info) return;
  const item = selectedDvbFrontend();
  const adapter = Number(document.getElementById('satAdapter')?.value || 0);
  const frontend = Number(document.getElementById('satFrontend')?.value || 0);
  const device = String(item?.device || `/dev/dvb/adapter${adapter}/frontend${frontend}`);
  const model = String(item?.model || item?.frontend_name || '').trim();
  const mode = Number(item?.driver_mode ?? -1);
  const modeNames = language === 'ru'
    ? ['мультисвитч', 'прямой / DiSEqC', 'Unicable']
    : (language === 'hr' ? ['multiswitch', 'izravno / DiSEqC', 'Unicable'] :
      ['multiswitch', 'direct / DiSEqC', 'Unicable']);
  const modeText = mode >= 0 && mode <= 2 ? ` · Mode ${mode}: ${modeNames[mode]}` : '';
  const shownPrefix = prefix || uiBiText('Выбран','Selected');
  const externalText = item?.external_in_use ? ' · ' + externalDvbOwnerLabel(item) : '';
  info.textContent = `${shownPrefix} ${device}${model ? ` · ${model}` : ''}${modeText}${externalText}`;
}
function updateSatelliteCapabilityInfo() {
  const info = document.getElementById('satDvbInfo');
  if (!info) return;
  if (!dvbCapabilities.dvbsrcAvailable) {
    info.textContent = uiBiText('Native Linux DVB недоступен на этом хосте.','Native Linux DVB is unavailable on this host.');
    return;
  }
  const yes = language === 'ru' ? 'да' : (language === 'hr' ? 'da' : 'yes');
  const no = language === 'ru' ? 'нет' : (language === 'hr' ? 'ne' : 'no');
  info.textContent = `Native Linux DVB · stream-id: ${dvbCapabilities.streamIdSupported ? yes : no} · diseqc-source: ${dvbCapabilities.diseqcSourceSupported ? yes : no}`;
}
// "LNB 1..4" identifies the configured satellite input (position 0..3)
// of the Unicable switch, not a separate SCR/UB channel. Keep the wire
// value 0-based so existing EN50494/EN50607 tune commands are unchanged.
function unicableLnbOptionLabel(position) {
  if (position < 4) return 'LNB ' + (position + 1) + ' · ' +
    subtitleUiTriText('позиция ', 'position ', 'položaj ') + position;
  return subtitleUiTriText('Позиция ', 'Position ', 'Položaj ') + position +
    ' (LNB ' + (position + 1) + ')';
}
function unicablePositionOptions(mode, current=0) {
  const max = mode === 'en50494' ? 1 : 63;
  return Array.from({length:max+1},(_,i)=>
    '<option value="' + i + '"' + (Number(current) === i ? ' selected' : '') +
    '>' + unicableLnbOptionLabel(i) + '</option>').join('');
}
function refreshUnicablePositionSelect(select, mode) {
  if (!select) return;
  const max = mode === 'en50494' ? 1 : 63;
  const existing = Number(select.value || 0);
  const value = Number.isInteger(existing) && existing >= 0 ?
    Math.min(existing,max) : 0;
  if (select.dataset.unicableMode === mode && select.options.length === max+1)
    return;
  select.innerHTML = unicablePositionOptions(mode,value);
  select.dataset.unicableMode = mode;
}
function updateSatelliteUnicableUi(triggerSignal=false) {
  const item = selectedDvbFrontend();
  const driverMode = Number(item?.driver_mode ?? -1);
  const mode = String(document.getElementById('satUnicableMode')?.value || 'none');
  const enabled = !dvbReceptionIsTerrestrial() &&
    (mode === 'en50494' || mode === 'en50607');
  document.querySelectorAll('.sat-unicable-field').forEach(el => {
    el.style.display = enabled ? '' : 'none';
  });
  const userBand = document.getElementById('satUnicableUserBand');
  const position = document.getElementById('satUnicablePosition');
  if (userBand) {
    userBand.max = mode === 'en50494' ? '7' : '31';
    if (Number(userBand.value) > Number(userBand.max)) userBand.value = userBand.max;
  }
  refreshUnicablePositionSelect(position, mode);
  const diseqc = document.getElementById('satDiseqc');
  if (diseqc) {
    diseqc.disabled = enabled || driverMode === 2;
    if (diseqc.disabled) diseqc.value = '-1';
  }
  if (triggerSignal) {
    resetSatelliteServicesForTuneChange();
    updateSatelliteSignal();
  }
}

function applyTbsDriverModeUi() {
  const item = selectedDvbFrontend();
  const mode = Number(item?.driver_mode ?? -1);
  updateSatelliteUnicableUi(false);
  const hint = document.getElementById('satDriverModeHint');
  if (!hint) return;
  if (dvbReceptionIsTerrestrial()) {hint.textContent='';return;}
  const selectedUnicable = String(document.getElementById('satUnicableMode')?.value || 'none');
  const ru = [
    'Mode 0: multiswitch / quattro или quad LNB; выбор A–D доступен для спутникового входа.',
    'Mode 1: прямое подключение LNB; DiSEqC A–D передаётся выбранному frontend.',
    selectedUnicable === 'none'
      ? 'Mode 2: Unicable. Выберите EN50494 или EN50607/JESS и задайте User Band/SCR.'
      : 'Mode 2: Unicable активен. Обычный DiSEqC A–D отключён; позиция передаётся в SCR/JESS-команде.'
  ];
  const en = [
    'Mode 0: multiswitch / quattro or quad LNB; A–D remains available for satellite selection.',
    'Mode 1: direct LNB connection; DiSEqC A–D is sent to the selected frontend.',
    selectedUnicable === 'none'
      ? 'Mode 2: Unicable. Select EN50494 or EN50607/JESS and configure the User Band/SCR.'
      : 'Mode 2: Unicable enabled. Normal committed DiSEqC A–D is disabled; position is carried by the SCR/JESS command.'
  ];
  hint.textContent = mode >= 0 && mode <= 2 ? uiBiText(ru[mode], en[mode]) : '';
}

function refreshSatelliteAdapterOptions(preferredAdapter=null, preferredFrontend=null) {
  const adapterSelect = document.getElementById('satAdapter');
  if (!adapterSelect) return;
  const previous = preferredAdapter === null ? Number(adapterSelect.value || 0) : Number(preferredAdapter);
  const adapters = [...new Set(dvbAdapters.filter(dvbFrontendSupportsReception).map(item => Number(item.adapter)).filter(Number.isFinite))].sort((a,b)=>a-b);
  if (!adapters.length) {
    adapterSelect.innerHTML = '<option value="0">Adapter 0</option>';
    adapterSelect.value = '0';
    refreshSatelliteFrontendOptions(preferredFrontend);
    return;
  }
  adapterSelect.innerHTML = adapters.map(adapter => {
    const adapterItems = dvbAdapters.filter(item => Number(item.adapter) === adapter);
    const count = adapterItems.length;
    const activeCount = adapterItems.filter(item =>
      item.frontend_active === true || Number(item.consumers||0) > 0 ||
      item.usage_state === 'active').length;
    const assignedCount = adapterItems.filter(item =>
      Number(item.configured_streams||0) > 0).length;
    const activeTpCount = adapterItems.reduce((sum,item) =>
      sum + Number(item.active_transponder_count||0),0);
    const models = [...new Set(adapterItems.map(item => String(item.model || item.frontend_name || '').trim()).filter(Boolean))];
    const model = models.join(' / ');
    const externalCount = adapterItems.filter(item => item.external_in_use === true).length;
    const usage = externalCount
      ? ` · ${uiBiText('занято другими программами','external busy')} ${externalCount}/${count}`
      : (activeCount
        ? ` · ${uiBiText('используется','active')} ${activeCount}/${count}${activeTpCount ? ` · TP ${activeTpCount}` : ''}`
        : (assignedCount
          ? ` · ${uiBiText('назначено','assigned')} ${assignedCount}/${count}`
          : ` · ${uiBiText('свободен','free')}`));
    return `<option value="${adapter}">${model ? `${satEscape(model)} · ` : ''}Adapter ${adapter}${count > 1 ? ` · ${count} frontend` : ''}${usage}</option>`;
  }).join('');
  const selected = adapters.includes(previous) ? previous : adapters[0];
  adapterSelect.value = String(selected);
  refreshSatelliteFrontendOptions(preferredFrontend);
}

function dvbReceptionIsTerrestrial() {
  return document.getElementById('satReceptionType')?.value === 'terrestrial';
}
function dvbFrontendSupportsReception(item) {
  const modes = Array.isArray(item.delivery_systems) ? item.delivery_systems : [];
  if (!modes.length) return true; // Driver metadata may be unavailable while busy.
  return modes.some(system => dvbReceptionIsTerrestrial()
    ? (system === 'dvb-t' || system === 'dvb-t2')
    : (system === 'dvb-s' || system === 'dvb-s2'));
}
function satelliteDeliveryChanged() {
  const terrestrial = dvbReceptionIsTerrestrial();
  const id = document.getElementById('satStreamId');
  const label = document.getElementById('satStreamIdLabel');
  if (id) {
    id.disabled = terrestrial && document.getElementById('satDeliverySystem')?.value !== 'dvb-t2';
    if (id.disabled) id.value = '-1';
  }
  if (label) label.textContent = terrestrial ? 'PLP ID (DVB-T2)' : 'ISI / Stream ID';
  resetSatelliteServicesForTuneChange();
  if(!transponderScanPreparing)updateSatelliteSignal();
}
function setDvbReceptionMode(resetFrequency=true) {
  const terrestrial = dvbReceptionIsTerrestrial();
  const delivery = document.getElementById('satDeliverySystem');
  const modulation = document.getElementById('satModulation');
  const frequency = document.getElementById('satFrequency');
  if (!delivery || !modulation) return;
  const previous = delivery.value;
  delivery.innerHTML = terrestrial
    ? '<option value="dvb-t2">DVB-T2</option><option value="dvb-t">DVB-T</option>'
    : '<option value="dvb-s2">DVB-S2</option><option value="dvb-s">DVB-S</option>';
  delivery.value = [...delivery.options].some(o=>o.value===previous)
    ? previous : (terrestrial ? 'dvb-t2' : 'dvb-s2');
  modulation.innerHTML = terrestrial
    ? '<option value="auto">Auto</option><option value="qpsk">QPSK</option><option value="qam16">16QAM</option><option value="qam64">64QAM</option><option value="qam256">256QAM</option>'
    : '<option value="auto">Auto</option><option value="qpsk">QPSK</option><option value="8psk">8PSK</option><option value="16apsk">16APSK</option><option value="32apsk">32APSK</option>';
  if (frequency) {
    frequency.min=terrestrial?'42':'900';frequency.max=terrestrial?'1002':'14000';
    if (resetFrequency) frequency.value=terrestrial?'666':'11727';
  }
  document.querySelectorAll('.sat-satellite-only').forEach(el=>el.style.display=terrestrial?'none':'');
  document.querySelectorAll('.sat-terrestrial-only').forEach(el=>el.style.display=terrestrial?'':'none');
  updateSatelliteUnicableUi(false);
  applyTbsDriverModeUi();
  refreshSatelliteAdapterOptions();
  // A board may expose DVB-T only or DVB-T2 only. Prefer a delivery
  // system the selected frontend actually advertises.
  const current=dvbAdapters.find(a=>Number(a.adapter)===Number(document.getElementById('satAdapter')?.value) &&
    Number(a.frontend)===Number(document.getElementById('satFrontend')?.value));
  const supported=Array.isArray(current?.delivery_systems)?current.delivery_systems:[];
  if (supported.length && !supported.includes(delivery.value)) {
    const candidate=[...delivery.options].find(o=>supported.includes(o.value));
    if (candidate) delivery.value=candidate.value;
  }
  const title=document.getElementById('satAddTitle');
  if (title) title.textContent=terrestrial
    ? subtitleUiTriText('Добавить канал — DVB-T/T2','Add channel — DVB-T/T2','Dodaj kanal — DVB-T/T2')
    : subtitleUiTriText('Добавить канал — DVB-S/S2','Add channel — DVB-S/S2','Dodaj kanal — DVB-S/S2');
  satelliteDeliveryChanged();
}

function satelliteTunePayload() {
  const adapter = Number(document.getElementById('satAdapter')?.value || 0);
  const frontend = Number(document.getElementById('satFrontend')?.value || 0);
  return {
    adapter,
    frontend,
    frequency_mhz:Number(document.getElementById('satFrequency')?.value || 0),
    symbol_rate:Number(document.getElementById('satSymbolRate')?.value || 0),
    bandwidth_hz:Number(document.getElementById('satBandwidth')?.value || 8000000),
    polarity:document.getElementById('satPolarity')?.value || 'H',
    delivery_system:document.getElementById('satDeliverySystem')?.value || 'dvb-s2',
    modulation:document.getElementById('satModulation')?.value || 'auto',
    fec:document.getElementById('satFec')?.value || 'auto',
    diseqc_source:Number(document.getElementById('satDiseqc')?.value ?? -1),
    lnb_lof1_mhz:Number(document.getElementById('satLof1')?.value || 9750),
    lnb_lof2_mhz:Number(document.getElementById('satLof2')?.value || 10600),
    lnb_slof_mhz:Number(document.getElementById('satSlof')?.value || 11700),
    unicable_mode:document.getElementById('satUnicableMode')?.value || 'none',
    unicable_user_band:Number(document.getElementById('satUnicableUserBand')?.value ?? -1),
    unicable_frequency_mhz:Number(document.getElementById('satUnicableFrequency')?.value || 0),
    unicable_position:Number(document.getElementById('satUnicablePosition')?.value ?? 0),
    unicable_pin:Number(document.getElementById('satUnicablePin')?.value ?? -1),
    stream_id:Number(document.getElementById('satStreamId')?.value ?? -1),
    hold_lock:!!document.getElementById('satHoldLock')?.checked
  };
}
function updateSatelliteMeters(data={}) {
  const signal = Math.max(0, Math.min(100, Number(data.signal || 0)));
  const quality = Math.max(0, Math.min(100, Number(data.quality || 0)));
  const signalValue = document.getElementById('satSignalValue');
  const qualityValue = document.getElementById('satQualityValue');
  const signalBar = document.getElementById('satSignalBar');
  const qualityBar = document.getElementById('satQualityBar');
  const lock = document.getElementById('satLock');
  if (signalValue) signalValue.textContent = `${Math.round(signal)}%${Number.isFinite(Number(data.signal_db)) ? ` / ${Number(data.signal_db).toFixed(1)} dB` : ''}`;
  if (qualityValue) qualityValue.textContent = `${Math.round(quality)}%${Number.isFinite(Number(data.cnr_db)) ? ` / C/N ${Number(data.cnr_db).toFixed(1)} dB` : ''}`;
  if (signalBar) signalBar.style.width = `${signal}%`;
  if (qualityBar) qualityBar.style.width = `${quality}%`;
  if (lock) {
    lock.textContent = data.locked ? 'LOCK' : 'NO LOCK';
    lock.classList.toggle('locked', !!data.locked);
  }
}
function stopSatelliteSignalPolling() {
  satelliteDiscoverCancel = true;
  clearInterval(satelliteSignalTimer);
  satelliteSignalTimer = null;
  ++satelliteTuneGeneration;
  if (satelliteSignalController) satelliteSignalController.abort();
  satelliteSignalController = null;
  satelliteSignalPending = false;
  satelliteScanning = false;
}
function resetSatelliteServicesForTuneChange() {
  satelliteServices = [];
  satelliteLastScan = null;
  const services = document.getElementById('satServices');
  const count = document.getElementById('satFoundCount');
  if (count) count.textContent = '0';
  if (services) services.innerHTML = '<div class="sat-empty">Параметры тюнера изменены. Выполните сканирование заново.</div>';
}
function satelliteAdapterChanged() {
  ++satelliteTuneGeneration;
  if (satelliteSignalController) satelliteSignalController.abort();
  satelliteSignalController = null;
  satelliteSignalPending = false;
  refreshSatelliteFrontendOptions();
  applySelectedDvbFrontendTuneToForm();
  resetSatelliteServicesForTuneChange();
  updateSatelliteDeviceInfo();
  updateSatelliteSignal();
}
function satelliteFrontendChanged() {
  ++satelliteTuneGeneration;
  if (satelliteSignalController) satelliteSignalController.abort();
  satelliteSignalController = null;
  satelliteSignalPending = false;
  applySelectedDvbFrontendTuneToForm();
  resetSatelliteServicesForTuneChange();
  applyTbsDriverModeUi();
  updateSatelliteDeviceInfo();
  updateSatelliteSignal();
}
async function updateSatelliteSignal() {
  if (document.hidden || satelliteScanning || satelliteSignalPending || !document.getElementById('satFrequency')) return;
  if (selectedDvbFrontend()?.external_in_use === true) {
    updateSatelliteDeviceInfo();
    return;
  }
  const generation = satelliteTuneGeneration;
  const payload = satelliteTunePayload();
  const controller = new AbortController();
  satelliteSignalController = controller;
  satelliteSignalPending = true;
  try {
    const response = await fetch('/api/dvb-signal', {
      method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(payload), signal:controller.signal
    });
    const data = await response.json();
    if (generation !== satelliteTuneGeneration || controller !== satelliteSignalController) return;
    updateSatelliteMeters(data);
    const info = document.getElementById('satDeviceInfo');
    if (info) {
      const actualAdapter = Number(data.adapter ?? payload.adapter);
      const actualFrontend = Number(data.frontend ?? payload.frontend);
      const device = data.device || `/dev/dvb/adapter${actualAdapter}/frontend${actualFrontend}`;
      const model = String(data.frontend_model || data.frontend_name || '').trim();
      const mode = Number(data.driver_mode ?? -1);
      const currentTune = data.signal_for_active_tune === true;
      const status = data.locked
        ? (data.lock_inferred_from_ts === true ? ' · TS ACTIVE' : ' · LOCK')
        : (data.frontend_lock_known === false
          ? ' · LOCK ?' : ' · NO LOCK');
      info.textContent = data.error && !data.locked
        ? `${device}: ${data.error}`
        : `${device}${model ? ` · ${model}` : ''}${mode >= 0 ? ` · Mode ${mode}` : ''}${currentTune
            ? ' · ' + uiBiText('текущий TP (без перенастройки)', 'current TP (read-only)')
            : ` · ISI ${payload.stream_id >= 0 ? payload.stream_id : 'Auto'} · DiSEqC ${diseqcSourceLabel(payload.diseqc_source)}`}${status}`;
    }
  } catch (error) {
    if (error?.name === 'AbortError') return;
    const info = document.getElementById('satDeviceInfo');
    if (info && generation === satelliteTuneGeneration) info.textContent = 'Ошибка чтения DVB frontend';
  } finally {
    if (controller === satelliteSignalController) {
      satelliteSignalController = null;
      satelliteSignalPending = false;
    }
  }
}
function scheduleSatelliteSignalPolling() {
  clearInterval(satelliteSignalTimer);
  satelliteSignalTimer = setInterval(updateSatelliteSignal, 2500);
  updateSatelliteSignal();
}
async function loadSatelliteAdapters(suppressInitialSignal=false,preferredTune=null) {
  const info = document.getElementById('satDeviceInfo');
  try {
    const response = await fetch('/api/dvb-adapters', {cache:'no-store'});
    const data = await response.json();
    await loadCamClients();
    const adapterBeforeLoad = preferredTune ? Number(preferredTune.adapter) :
      Number(document.getElementById('satAdapter')?.value || 0);
    const frontendBeforeLoad = preferredTune ? Number(preferredTune.frontend) :
      Number(document.getElementById('satFrontend')?.value || 0);
    dvbAdapters = Array.isArray(data.adapters) ? data.adapters : [];
    dvbCapabilities = {
      dvbsrcAvailable:!!data.native_dvb_available,
      streamIdSupported:!!data.native_stream_id_supported,
      diseqcSourceSupported:!!data.native_diseqc_source_supported
    };
    updateSatelliteCapabilityInfo();
    if (!(data.native_dvb_available ?? data.native_dvb_available)) {
      refreshSatelliteAdapterOptions(adapterBeforeLoad, frontendBeforeLoad);
      if (info) info.textContent = 'Нативный DVB-S/S2 frontend доступен только в Linux.';
      return;
    }
    if (!dvbAdapters.length) {
      refreshSatelliteAdapterOptions(adapterBeforeLoad, frontendBeforeLoad);
      if (info) info.textContent = 'DVB frontend не обнаружен в /dev/dvb.';
      return;
    }
    const adapters = [...new Set(dvbAdapters.filter(dvbFrontendSupportsReception).map(item => Number(item.adapter)).filter(Number.isFinite))];
    const preferredAdapter = adapters.includes(adapterBeforeLoad)
      ? adapterBeforeLoad
      : Number(dvbAdapters[0].adapter || 0);
    const preferredFrontend = dvbAdapters.some(item => Number(item.adapter) === preferredAdapter && Number(item.frontend) === frontendBeforeLoad)
      ? frontendBeforeLoad
      : Number((dvbAdapters.find(item => Number(item.adapter) === preferredAdapter) || dvbAdapters[0]).frontend || 0);
    refreshSatelliteAdapterOptions(preferredAdapter, preferredFrontend);
    if(!preferredTune)applySelectedDvbFrontendTuneToForm();
    updateSatelliteDeviceInfo();
    if(!suppressInitialSignal)updateSatelliteSignal();
  } catch (error) {
    dvbAdapters = [];
    refreshSatelliteAdapterOptions();
    if (info) info.textContent = 'Не удалось получить список DVB frontend';
  }
}
function renderSatelliteServices() {
  const container = document.getElementById('satServices');
  const count = document.getElementById('satFoundCount');
  if (count) count.textContent = String(satelliteServices.length);
  if (!container) return;
  if (!satelliteServices.length) {
    container.innerHTML = '<div class="sat-empty">Каналы не найдены. Проверьте частоту, Symbol Rate, поляризацию и уровень сигнала.</div>';
    return;
  }
  container.innerHTML = `
    <div class="sat-service-head"><span><input id="satSelectAll" type="checkbox" checked onchange="toggleAllSatelliteServices(this.checked)" /></span><span>Канал</span><span>Провайдер</span><span>Доступ</span><span>SID</span><span>PMT PID</span></div>
    ${satelliteServices.map((service,index)=>`
      <label class="sat-service-row">
        <input class="sat-service-check" type="checkbox" data-index="${index}" ${service.pmt_ready===false ? 'disabled' : 'checked'} />
        <span class="sat-service-name" title="${satEscape(service.name)}">${satEscape(service.name || ('Service ' + service.service_id))}</span>
        <span class="sat-service-provider" title="${satEscape(service.provider)}">${satEscape(service.provider || '—')}</span>
        <span><span class="sat-access ${service.scrambled ? 'ca' : (service.pmt_ready===false ? 'unknown' : 'fta')}" title="${service.scrambled ? 'Кодированный канал (CA)' : (service.pmt_ready===false ? 'PMT/PID ещё не получены' : 'Открытый канал (FTA)')}">${service.scrambled ? 'КОД.' : (service.pmt_ready===false ? 'ПРОВ.' : 'FTA')}</span></span>
        <span>${Number(service.service_id || 0)}</span>
        <span title="PCR PID: ${Number(service.pcr_pid || 0)}; PIDs: ${(Array.isArray(service.stream_pids) ? service.stream_pids : []).join(', ')}">${Number(service.pmt_pid || 0)}</span>
      </label>`).join('')}`;
}
function toggleAllSatelliteServices(checked) {
  document.querySelectorAll('.sat-service-check:not(:disabled)').forEach(input => { input.checked = checked; });
}
// V10.8.363: identify connected SCR satellite positions without ever
// retuning a frontend reserved by a configured DVB stream.
async function discoverSatelliteLnbs() {
  if (satelliteScanning || satelliteDiscoverRunning) return;
  const base = satelliteTunePayload();
  const status = document.getElementById('satDiscoverStatus');
  const button = document.getElementById('satDiscoverButton');
  const cancel = document.getElementById('satDiscoverCancel');
  const holder = document.getElementById('satDiscoverResults');
  const mode = base.unicable_mode;
  const tr = (ru,en) => uiBiText(ru,en);
  if (mode !== 'en50494' && mode !== 'en50607') {
    if (status) status.textContent = tr('Выберите Unicable I или II.', 'Select Unicable I or II.');
    return;
  }
  // The backend independently enforces these checks on every probe.
  const frontend = dvbAdapters.find(a => Number(a.adapter) === base.adapter &&
    Number(a.frontend) === base.frontend);
  if (!frontend) {
    if (status) status.textContent = tr('Тюнер не найден.', 'Frontend not found.');
    return;
  }
  if (frontend.in_use || Number(frontend.configured_streams || 0) > 0) {
    if (status) status.textContent = tr(
      'Тюнер занят каналами. Поиск запрещён: выберите свободный DVB frontend.',
      'Frontend is assigned to channels. Select an unassigned DVB frontend.');
    return;
  }
  const probes = [
    {name:'Astra 19.2°E', frequency_mhz:11993, symbol_rate:27500, polarity:'H', delivery_system:'dvb-s', modulation:'qpsk', fec:'3/4'},
    {name:'Hot Bird 13°E', frequency_mhz:10992, symbol_rate:27500, polarity:'V', delivery_system:'dvb-s', modulation:'qpsk', fec:'2/3'},
    {name:'Astra 23.5°E', frequency_mhz:11739, symbol_rate:29900, polarity:'V', delivery_system:'dvb-s2', modulation:'8psk', fec:'3/4'},
    {name:'Astra 28.2°E', frequency_mhz:10773, symbol_rate:23000, polarity:'H', delivery_system:'dvb-s2', modulation:'8psk', fec:'3/4'}
  ];
  const results = [];
  const positions = mode === 'en50494' ? 2 : 4;
  const lockedControls = ['satAdapter','satFrontend','satUnicableMode',
    'satUnicableUserBand','satUnicableFrequency','satUnicablePin',
    'satLof1','satLof2','satSlof'];
  const setLocked = locked => lockedControls.forEach(id => {
    const el = document.getElementById(id);
    if (el) el.disabled = locked;
  });
  const render = () => {
    if (!holder) return;
    holder.innerHTML = '';
    const table = document.createElement('table');
    table.style.cssText = 'width:100%;border-collapse:collapse;text-align:left;font-size:12px';
    const head = document.createElement('tr');
    for (const text of [tr('Позиция','Position'),tr('Статус','Status'),
      tr('Спутник / NIT','Satellite / NIT'),tr('Сервисы','Services')]) {
      const th = document.createElement('th');
      th.textContent = text;
      th.style.padding = '6px';
      head.appendChild(th);
    }
    table.appendChild(head);
    for (const item of results) {
      const trEl = document.createElement('tr');
      const values = [String(item.position + 1) + ' / ' + item.position,
        item.status, item.satellite, String(item.services)];
      for (const value of values) {
        const td = document.createElement('td');
        td.textContent = value;
        td.style.cssText = 'padding:6px;border-top:1px solid var(--border,#343d4c)';
        trEl.appendChild(td);
      }
      table.appendChild(trEl);
    }
    holder.appendChild(table);
  };
  satelliteDiscoverRunning = true;
  satelliteDiscoverCancel = false;
  satelliteScanning = true;
  clearInterval(satelliteSignalTimer);
  satelliteSignalTimer = null;
  ++satelliteTuneGeneration;
  if (satelliteSignalController) satelliteSignalController.abort();
  satelliteSignalController = null;
  satelliteSignalPending = false;
  if (button) button.disabled = true;
  if (cancel) cancel.style.display = '';
  setLocked(true);
  try {
    for (let position = 0; position < positions && !satelliteDiscoverCancel; ++position) {
      let match = null;
      let errorMessage = '';
      for (const probe of probes) {
        if (satelliteDiscoverCancel) break;
        if (status) status.textContent =
          tr('Проверка LNB ', 'Checking LNB ') + (position + 1) +
          ' / ' + probe.name + ' — ' + probe.frequency_mhz + ' MHz';
        const payload = {...base, ...probe, unicable_position:position,
          discover_lnb:true, hold_lock:false};
        try {
          const response = await fetch('/api/dvb-scan', {method:'POST',
            headers:{'Content-Type':'application/json'}, body:JSON.stringify(payload)});
          if (!response.ok) throw new Error('HTTP ' + response.status);
          const data = await response.json();
          const count = Number(data.service_count || 0);
          if (data.error && !data.locked) {
            errorMessage = String(data.error);
            if (/assigned|not available|User Band|requires|invalid/i.test(errorMessage))
              throw new Error(errorMessage);
          }
          if (data.locked && count > 0) {
            const nit = String(data.nit_orbital_position || '').trim();
            const network = String(data.nit_network_name || '').trim();
            match = {position,
              status:tr('LOCK + DVB таблицы','LOCK + DVB tables'),
              satellite:(nit ? nit + ' (NIT)' : probe.name + ' (TP)') +
                (network ? ' · ' + network : ''),
              services:count};
            break;
          }
        } catch (error) {
          errorMessage = String(error.message || error);
          if (/assigned|not available|User Band|requires|invalid/i.test(errorMessage))
            throw error;
        }
      }
      if (satelliteDiscoverCancel) break;
      results.push(match || {position, status:tr('Не определено','Not identified'),
        satellite:errorMessage && !/did not lock|No satellite signal/i.test(errorMessage)
          ? errorMessage : tr('Нет LOCK на проверенных TP', 'No lock on tested TPs'),
        services:0});
      render();
    }
    if (status) status.textContent = satelliteDiscoverCancel
      ? tr('Поиск остановлен.', 'Discovery stopped.')
      : tr('Поиск завершён. Пустые позиции не подтверждены.', 'Discovery finished. Empty positions are not proven.');
  } catch (error) {
    if (status) status.textContent = tr('Поиск остановлен: ', 'Discovery stopped: ') +
      String(error.message || error);
  } finally {
    satelliteDiscoverCancel = true;
    satelliteDiscoverRunning = false;
    satelliteScanning = false;
    setLocked(false);
    if (button) button.disabled = false;
    if (cancel) cancel.style.display = 'none';
    // Never resume background retune polling after discovery.
    clearInterval(satelliteSignalTimer);
    satelliteSignalTimer = null;
  }
}
function cancelSatelliteDiscovery() {
  satelliteDiscoverCancel = true;
  const status = document.getElementById('satDiscoverStatus');
  if (status) status.textContent = uiBiText(
    'Остановка после текущей проверки...', 'Stopping after the current probe...');
}
async function startSatelliteScan() {
  if (satelliteDiscoverRunning) return;
  const button = document.getElementById('satScanButton');
  const status = document.getElementById('satScanStatus');
  if (selectedDvbFrontend()?.external_in_use === true) {
    if (status) status.textContent = externalDvbOwnerLabel(selectedDvbFrontend());
    return;
  }
  satelliteScanning = true;
  clearInterval(satelliteSignalTimer);
  satelliteSignalTimer = null;
  ++satelliteTuneGeneration;
  const generation = satelliteTuneGeneration;
  if (satelliteSignalController) satelliteSignalController.abort();
  satelliteSignalController = null;
  satelliteSignalPending = false;
  const payload = satelliteTunePayload();
  const holdLock = !!payload.hold_lock;
  if (button) button.disabled = true;
  if (status) status.textContent = `Сканирование /dev/dvb/adapter${payload.adapter}/frontend${payload.frontend}${holdLock ? ' · удержание LOCK' : ''}...`;
  try {
    const response = await fetch('/api/dvb-scan', {
      method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(payload)
    });
    const data = await response.json();
    if (generation !== satelliteTuneGeneration) return;
    const actualAdapter = Number(data.adapter ?? payload.adapter);
    const actualFrontend = Number(data.frontend ?? payload.frontend);
    if (actualAdapter !== payload.adapter || actualFrontend !== payload.frontend) {
      throw new Error(`DVB scan adapter mismatch: requested ${payload.adapter}:${payload.frontend}, server used ${actualAdapter}:${actualFrontend}`);
    }
    updateSatelliteMeters(data);
    satelliteServices = Array.isArray(data.services) ? data.services : [];
    satelliteLastScan = {adapter:actualAdapter, frontend:actualFrontend, device:data.device || `/dev/dvb/adapter${actualAdapter}/frontend${actualFrontend}`, streamId:Number(data.stream_id ?? payload.stream_id), diseqcSource:Number(data.diseqc_source ?? payload.diseqc_source)};
    renderSatelliteServices();
    if (status) {
      const caCount = satelliteServices.filter(service=>service.scrambled === true).length;
      const pendingCount = satelliteServices.filter(service=>service.pmt_ready === false).length;
      const ftaCount = satelliteServices.filter(service=>service.scrambled !== true && service.pmt_ready !== false).length;
      const scanDevice = satelliteLastScan?.device || `/dev/dvb/adapter${payload.adapter}/frontend${payload.frontend}`;
      status.textContent = data.error && !satelliteServices.length
        ? `${scanDevice}: ${data.error}`
        : `${scanDevice} · ISI: ${payload.stream_id >= 0 ? payload.stream_id : 'Авто'} · DiSEqC: ${diseqcSourceLabel(payload.diseqc_source)} · Найдено: ${satelliteServices.length} · FTA: ${ftaCount} · Код.: ${caCount}${pendingCount ? ` · PMT: ${pendingCount} не готово` : ''}${data.error ? ` (${data.error})` : ''}`;
    }
  } catch (error) {
    satelliteServices = [];
    renderSatelliteServices();
    if (status) status.textContent = subtitleUiTriText('Ошибка сканирования DVB','DVB scan failed','DVB skeniranje nije uspjelo');
  } finally {
    satelliteScanning = false;
    if (button) button.disabled = false;
    // Do not restart background /api/dvb-signal polling after a scan. The scan
    // already produced the final signal/quality snapshot. Reopening dvbsrc here
    // can race the Start button of a newly saved tile and make the real stream
    // fail with frontend open/EBUSY. Changing tuner parameters still
    // performs an explicit one-shot signal update.
    clearInterval(satelliteSignalTimer);
    satelliteSignalTimer = null;
  }
}
function updateSatelliteOutputHints(resetDefaults=false) {
  const type = document.getElementById('satOutputType')?.value || 'udp-vbr';
  const mode = document.getElementById('satOutputMode')?.value || 'listener';
  const host = document.getElementById('satOutputHost');
  const port = document.getElementById('satBasePort');
  const hostLabel = document.getElementById('satOutputHostLabel');
  const portLabel = document.getElementById('satOutputPortLabel');
  const modeRow = document.getElementById('satOutputModeRow');
  const srtRows = document.getElementById('satSrtOptions');
  const cbr = document.getElementById('satCbr');
  const bitrate = document.getElementById('satTargetBitrate');

  if (modeRow) modeRow.style.display = type === 'srt' ? '' : 'none';
  if (srtRows) srtRows.style.display = type === 'srt' ? 'contents' : 'none';

  const cbrSupported = type === 'udp-cbr' || type === 'udp-vbr' ||
    type === 'http' || type === 'hls' || type === 'srt';
  if (cbr) {
    if (type === 'udp-cbr') cbr.checked = true;
    if (type === 'udp-vbr') cbr.checked = false;
    if (!cbrSupported) cbr.checked = false;
    cbr.disabled = type === 'udp-cbr' || type === 'udp-vbr' || !cbrSupported;
  }
  if (bitrate) bitrate.disabled = !cbrSupported || !cbr?.checked;

  const defaults = {
    'udp-vbr':['239.255.10.1',5000,'Multicast / IP','Первый UDP порт'],
    'udp-cbr':['239.255.10.1',5000,'Multicast / IP','Первый UDP порт'],
    'rtp':['239.255.10.1',5000,'RTP IP / multicast','Первый RTP порт'],
    'srt':[mode === 'caller' ? '127.0.0.1' : '0.0.0.0',7001,
           mode === 'caller' ? 'SRT сервер' : 'SRT host / bind','Первый SRT порт'],
    'http':['127.0.0.1',Number(state.http_port||9000),'Адрес для ссылки','HTTP порт'],
    'hls':['127.0.0.1',Number(state.http_port||9000),'Адрес для ссылки','HLS порт'],
    'rtsp':['127.0.0.1',8554,'RTSP сервер','Первый RTSP порт'],
    'rtmp':['127.0.0.1',1935,'RTMP URL / host','RTMP порт'],
    'youtube':['',1935,'YouTube key / URL','Порт']
  };
  const d = defaults[type] || defaults['udp-vbr'];
  if (hostLabel) hostLabel.textContent = d[2];
  if (portLabel) portLabel.textContent = d[3];

  if (resetDefaults) {
    if (host) host.value = d[0];
    if (port) port.value = String(d[1]);
  }
  if (port) port.disabled = type === 'youtube';
  if (host) {
    host.placeholder =
      type === 'youtube' ? 'xxxx-xxxx-xxxx-xxxx или RTMP URL' :
      type === 'rtmp' ? 'rtmp://server/app/key или server.example.com' :
      type === 'rtsp' ? 'rtsp://server/app/name или IP сервера' :
      type === 'srt' && mode === 'caller' ? 'server.example.com или IP' :
      d[0];
  }
}
function withSatelliteNameInUri(uri, name) {
  const raw=String(uri || '');
  const label=String(name || '').trim().slice(0,80);
  if (!label || !raw.toLowerCase().startsWith('dvb://')) return raw;
  const q=raw.indexOf('?');
  const base=q>=0 ? raw.slice(0,q) : raw;
  const params=new URLSearchParams(q>=0 ? raw.slice(q+1) : '');
  params.set('satellite_name',label);
  return base+'?'+params.toString();
}
async function saveSelectedSatelliteChannels() {
  // Stop and abort modal probing before saving. The server-side stream startup
  // uses the same frontend gate, so even an already-dispatched probe must finish
  // and release dvbsrc before the tile can acquire the tuner.
  stopSatelliteSignalPolling();
  const satelliteName=String(document.getElementById('satName')?.value || '').trim().slice(0,80);
  const selected = [...document.querySelectorAll('.sat-service-check:checked')]
    .map(input => satelliteServices[Number(input.dataset.index)])
    .filter(Boolean)
    .map(item=>({...item,input_uri:withSatelliteNameInUri(item.input_uri,satelliteName)}));
  if (!selected.length) {
    alert('Выберите хотя бы один канал.');
    return;
  }
  const saveButton = document.getElementById('satSaveButton');
  if (saveButton) saveButton.disabled = true;
  const activationMode = document.getElementById('satActivationMode')?.value === 'ondemand' ? 'ondemand' : 'online';
  const satelliteOutputType = document.getElementById('satOutputType')?.value || 'udp-vbr';
  if (activationMode === 'ondemand' && !['http','hls'].includes(String(satelliteOutputType).toLowerCase())) {
    alert('OnDemand требует выход HTTP или HLS. Для UDP/RTP/SRT/RTSP/RTMP выберите Online.');
    if (saveButton) saveButton.disabled = false;
    return;
  }
  const payload = {
    channels:selected,
    output_type:document.getElementById('satOutputType')?.value || 'udp-vbr',
    output_mode:document.getElementById('satOutputMode')?.value || 'listener',
    output_host:document.getElementById('satOutputHost')?.value || '',
    base_port:Number(document.getElementById('satBasePort')?.value || 5000),
    cbr:document.getElementById('satCbr')?.checked === true,
    target_bitrate_kbps:Number(document.getElementById('satTargetBitrate')?.value || 12000),
    interface_address:document.getElementById('satOutputInterface')?.value || '',
    srt_latency_ms:Number(document.getElementById('satSrtLatency')?.value || 120),
    srt_passphrase:document.getElementById('satSrtPassphrase')?.value || '',
    srt_streamid:document.getElementById('satSrtStreamId')?.value || '',
    srt_pbkeylen:Number(document.getElementById('satSrtPbKeyLen')?.value || 16),
    conditional_access_client:document.getElementById('satCamClientSelect')?.value || '',
    activation_mode:activationMode,
    auto_start:activationMode === 'online' && document.getElementById('satAutoStart')?.checked === true
  };
  try {
    const response = await fetch('/api/dvb-add-channels', {
      method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(payload)
    });
    const result = await response.json();
    if (result.error) throw new Error(result.error);
    closeModal();
    fetchState();
  } catch (error) {
    alert(error.message || 'Не удалось сохранить спутниковые каналы');
    if (saveButton) saveButton.disabled = false;
  }
}
// V538: prepopulate the existing satellite scanner from the selected TP.
// This is deliberately separate from starting a scan: only the operator can
// click the existing "Scan channels" button after reviewing parameters.
function applyTransponderScanTune(tune) {
  if(!tune)return false;
  const adapter=dvbAdapters.find(d=>Number(d.adapter)===tune.adapter &&
    Number(d.frontend)===tune.frontend);
  if(!adapter || adapter.external_in_use===true ||
     adapter.frontend_active===true)return false;
  const adapterSelect=document.getElementById('satAdapter');
  const frontendSelect=document.getElementById('satFrontend');
  if(!adapterSelect || !frontendSelect)return false;
  adapterSelect.value=String(tune.adapter);
  refreshSatelliteFrontendOptions(tune.frontend);
  if(Number(frontendSelect.value)!==tune.frontend)return false;
  const setValue=(name,value)=>{
    const field=document.getElementById(name);
    if(field && value!==null && value!==undefined &&
       (!Number.isNaN(value)) && value!=='')field.value=String(value);
  };
  setValue('satName',tune.satellite_name);
  setValue('satFrequency',tune.frequency_mhz);
  setValue('satSymbolRate',tune.symbol_rate);
  setValue('satBandwidth',tune.bandwidth_hz);
  setValue('satPolarity',tune.polarity);
  setValue('satDeliverySystem',tune.delivery_system);
  setValue('satModulation',tune.modulation);
  setValue('satFec',tune.fec);
  setValue('satDiseqc',tune.diseqc_source);
  setValue('satStreamId',tune.stream_id);
  setValue('satUnicableMode',tune.unicable_mode);
  setValue('satUnicableUserBand',tune.unicable_user_band);
  setValue('satUnicableFrequency',tune.unicable_frequency_mhz);
  setValue('satUnicablePosition',tune.unicable_position);
  setValue('satUnicablePin',tune.unicable_pin);
  setValue('satLof1',tune.lnb_lof1_mhz);
  setValue('satLof2',tune.lnb_lof2_mhz);
  setValue('satSlof',tune.lnb_slof_mhz);
  updateSatelliteUnicableUi(false);
  updateSatelliteDeviceInfo();
  return true;
}

// V539: persist only the TP tuning fields; channel PID/PNR, output links,
// middleware, CAM and IDs remain untouched on the server. Does not auto start.
async function saveExistingTransponderTune(){
  if(!activeTransponderEdit||satelliteScanning)return false;
  const button=document.getElementById('satSaveTransponderButton');
  const selection=document.getElementById('satExistingTransponder');
  if(!selection||selection.value!==activeTransponderEdit.group_key)return false;
  const chosen=activeTransponderEdit;
  const tune=satelliteTunePayload();
  const terrestrial=tune.delivery_system==='dvb-t'||tune.delivery_system==='dvb-t2';
  const validBandwidth=[1712000,5000000,6000000,7000000,8000000,10000000]
    .includes(tune.bandwidth_hz);
  const validFrequency=Number.isFinite(tune.frequency_mhz)&&
    (terrestrial?(tune.frequency_mhz>=42&&tune.frequency_mhz<=1002):
      tune.frequency_mhz>=900&&tune.frequency_mhz<=14000);
  if(!validFrequency || (terrestrial?!validBandwidth:
     !(Number.isFinite(tune.symbol_rate)&&tune.symbol_rate>=100&&
       tune.symbol_rate<=60000))){
    uiError(tileLayoutText('Неверная частота или полоса/символьная скорость',
      'Invalid frequency or bandwidth/symbol rate',
      'Neispravna frekvencija ili širina pojasa/simbolna brzina',
      'Ungültige Frequenz oder Bandbreite/Symbolrate'));
    return false;
  }
  const ok=window.confirm(terrestrial?tileLayoutText(
    'Сохранить настройки мультиплекса «'+chosen.label+
      '» для '+chosen.streams.length+' каналов? Каналы останутся остановленными.',
    'Save multiplex settings for “'+chosen.label+
      '” across '+chosen.streams.length+' channels? Channels will remain stopped.',
    'Spremiti postavke multipleksa „'+chosen.label+
      '” za '+chosen.streams.length+' kanala? Kanali će ostati zaustavljeni.',
    'Multiplex-Einstellungen „'+chosen.label+
      '“ für '+chosen.streams.length+' Kanäle speichern? Kanäle bleiben gestoppt.')
    :subtitleUiTriText(
    'Сохранить параметры транспондера «'+chosen.label+
      '» для '+chosen.streams.length+' каналов? Каналы останутся остановленными.',
    'Save tuning for transponder “'+chosen.label+
      '” across '+chosen.streams.length+' channels? Channels will remain stopped.',
    'Spremiti postavke transpondera „'+chosen.label+
      '” za '+chosen.streams.length+' kanala? Kanali će ostati zaustavljeni.'));
  if(!ok)return false;
  if(button)button.disabled=true;
  try{
    const data=await fetchJson('/api/dvb-transponder/edit',{
      method:'POST',headers:{
        'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'
      },
      body:JSON.stringify({
        streams:chosen.streams,
        tune,
        satellite_name:String(document.getElementById('satName')?.value||'').trim()
      })
    },15000);
    if(data.result!=='ok')throw Error(data.error||'Transponder save failed');
    closeModal();
    await fetchState();
    window.alert(terrestrial?tileLayoutText(
      'Параметры мультиплекса сохранены. Каналы остаются остановленными.',
      'Multiplex settings saved. Channels remain stopped.',
      'Postavke multipleksa spremljene. Kanali ostaju zaustavljeni.',
      'Multiplex-Einstellungen gespeichert. Kanäle bleiben gestoppt.')
      :subtitleUiTriText(
      'Параметры транспондера сохранены. Каналы остаются остановленными.',
      'Transponder settings saved. Channels remain stopped.',
      'Postavke transpondera spremljene. Kanali ostaju zaustavljeni.'));
    return true;
  }catch(error){
    uiError(error?.message||String(error));
    return false;
  }finally{
    if(button)button.disabled=false;
  }
}

function openAddChannelModal(initialTransponderTune=null) {
  const modalGeneration=++satelliteModalGeneration;
  const editing=!!initialTransponderTune?.group_key;
  const editingTerrestrial=editing &&
    ['dvb-t','dvb-t2'].includes(initialTransponderTune.delivery_system);
  const editGroup=editing ? findTransponderGroupForScan(
    initialTransponderTune.group_key,state.streams||[]) : null;
  activeTransponderEdit=editing&&editGroup?{
    group_key:initialTransponderTune.group_key,
    label:editGroup.title,
    streams:editGroup.streams.map(s=>({id:String(s.id),
      expected_input_uri:String(s.input_uri||'')}))
  }:null;
  satelliteServices = [];
  openModal(`
    <h2 id="satAddTitle">${editingTerrestrial?tileLayoutText('Редактирование мультиплекса — DVB-T/T2','Edit multiplex — DVB-T/T2','Uredi multipleks — DVB-T/T2','Multiplex bearbeiten — DVB-T/T2'):
      editing?subtitleUiTriText('Редактирование транспондера — DVB-S/S2','Edit transponder — DVB-S/S2','Uredi transponder — DVB-S/S2'):
      subtitleUiTriText('Добавить канал — DVB-S/S2','Add channel — DVB-S/S2','Dodaj kanal — DVB-S/S2')}</h2>
    ${editing&&editGroup? `
    <div class="tp-scan-context">
      <label for="satExistingTransponder">${editingTerrestrial?tileLayoutText(
        'Выбранный мультиплекс DVB-T/T2','Selected DVB-T/T2 multiplex',
        'Odabrani DVB-T/T2 multipleks','Ausgewählter DVB-T/T2-Multiplex'):
        subtitleUiTriText('Выбранный транспондер из списка плиток','Selected transponder from tile group','Odabrani transponder iz grupe pločica')}</label>
      <select id="satExistingTransponder" disabled>
        <option selected value="${escapeHtmlValue(activeTransponderEdit.group_key)}">${escapeHtmlValue(editGroup.title)}</option>
      </select>
      <small>${editingTerrestrial?tileLayoutText(
         'MUX и PLP выбраны автоматически. Изменения применяются ко всем каналам выбранного мультиплекса без изменения выходов, SID, PID и CAM.',
         'MUX and PLP selected automatically. Apply tuning to all channels without changing outputs, SID, PID or CAM.',
         'MUX i PLP odabrani automatski. Postavke se primjenjuju na sve kanale bez promjena izlaza, SID, PID ili CAM.',
         'MUX und PLP automatisch gewählt. Alle Kanäle werden abgestimmt, Ausgänge, SID, PID und CAM bleiben unverändert.'):
         subtitleUiTriText('Выбран автоматически. Изменения сохраняются для всех каналов этого TP без изменения выходов, SID и CAM.','Selected automatically. Saves tuning for all channels in this TP without changing outputs, SID or CAM.','Automatski odabran. Spremanje podešavanja za sve kanale TP-a bez promjene izlaza, SID-a ili CAM-a.')}</small>
    </div>`:''}
    <div class="sat-signal-panel">
      <div class="sat-meter"><div class="sat-meter-head"><span>Сигнал</span><strong id="satSignalValue">0%</strong></div><div class="sat-bar"><span id="satSignalBar"></span></div></div>
      <div class="sat-meter"><div class="sat-meter-head"><span>Качество</span><strong id="satQualityValue">0%</strong></div><div class="sat-bar"><span id="satQualityBar"></span></div></div>
      <span id="satLock" class="sat-lock">NO LOCK</span>
    </div>
    <div class="sat-form">
      <div class="sat-field"><label>${subtitleUiTriText('Тип приёма','Reception type','Vrsta prijema')}</label><select id="satReceptionType" onchange="setDvbReceptionMode()"><option value="satellite">DVB-S/S2</option><option value="terrestrial">DVB-T/T2</option></select></div>
      <div class="sat-field"><label>Adapter</label><select id="satAdapter" onchange="satelliteAdapterChanged()"><option value="0">Adapter 0</option></select></div>
      <div class="sat-field"><label>Frontend</label><select id="satFrontend" onchange="satelliteFrontendChanged()"><option value="0">Frontend 0</option></select></div>
      <div class="sat-field"><label ${subtitleUiTriAttrs('Название источника','Source / network name','Naziv izvora / mreže')}>
        ${subtitleUiTriText('Название источника','Source / network name','Naziv izvora / mreže')}</label>
        <small class="field-help" ${subtitleUiTriAttrs('Только подпись DVB-карты, настройку не меняет.','Card label only, does not affect tuning.','Samo oznaka kartice, bez promjene ugađanja.')}>
        ${subtitleUiTriText('Только подпись DVB-карты, настройку не меняет.','Card label only, does not affect tuning.','Samo oznaka kartice, bez promjene ugađanja.')}</small>
        <input id="satName" maxlength="80" placeholder="Astra 19.2°E" /></div>
      <div class="sat-field"><label>Частота, MHz</label><input id="satFrequency" type="number" min="900" max="14000" step="0.001" value="11727" onchange="updateSatelliteSignal()" /></div>
      <div class="sat-field sat-satellite-only"><label>Symbol Rate, kSym/s</label><input id="satSymbolRate" type="number" min="100" max="60000" step="1" value="27500" onchange="updateSatelliteSignal()" /></div>
      <div class="sat-field sat-terrestrial-only" style="display:none"><label>${subtitleUiTriText('Полоса канала','Channel bandwidth','Širina kanala')}</label><select id="satBandwidth" onchange="satelliteDeliveryChanged()"><option value="8000000">8 MHz</option><option value="7000000">7 MHz</option><option value="6000000">6 MHz</option><option value="5000000">5 MHz</option><option value="1712000">1.712 MHz</option><option value="10000000">10 MHz</option></select></div>
      <div class="sat-field sat-satellite-only"><label>Поляризация</label><select id="satPolarity" onchange="updateSatelliteSignal()"><option value="H">H — Horizontal</option><option value="V">V — Vertical</option></select></div>
      <div class="sat-field"><label>Стандарт</label><select id="satDeliverySystem" onchange="satelliteDeliveryChanged()"><option value="dvb-s2">DVB-S2</option><option value="dvb-s">DVB-S</option></select></div>
      <div class="sat-field"><label>Модуляция</label><select id="satModulation" onchange="updateSatelliteSignal()"><option value="auto">Auto</option><option value="qpsk">QPSK</option><option value="8psk">8PSK</option><option value="16apsk">16APSK</option><option value="32apsk">32APSK</option></select></div>
      <div class="sat-field sat-satellite-only"><label>FEC</label><select id="satFec" onchange="updateSatelliteSignal()"><option value="auto">Auto</option><option>1/2</option><option>2/3</option><option>3/4</option><option>4/5</option><option>5/6</option><option>7/8</option><option>8/9</option><option>9/10</option><option>3/5</option></select></div>
      <div class="sat-field sat-satellite-only"><label>DiSEqC source</label><select id="satDiseqc" onchange="updateSatelliteSignal()"><option value="-1">Отключён</option><option value="0">A (1)</option><option value="1">B (2)</option><option value="2">C (3)</option><option value="3">D (4)</option></select></div>
      <div class="sat-field sat-satellite-only"><label>LNB / SCR режим</label><select id="satUnicableMode" onchange="updateSatelliteUnicableUi(true);applyTbsDriverModeUi()"><option value="none">Universal / Legacy</option><option value="en50494">Unicable I — EN50494</option><option value="en50607">Unicable II / JESS — EN50607</option></select></div>
      <div class="sat-field sat-satellite-only sat-unicable-field" style="display:none"><label>User Band ID (0-based)</label><input id="satUnicableUserBand" type="number" min="0" max="31" value="0" onchange="updateSatelliteSignal()" /></div>
      <div class="sat-field sat-satellite-only sat-unicable-field" style="display:none"><label>User Band frequency, MHz</label><input id="satUnicableFrequency" type="number" min="950" max="2150" step="1" value="1210" onchange="updateSatelliteSignal()" /></div>
      <div class="sat-field sat-satellite-only sat-unicable-field" style="display:none"><label ${subtitleUiTriAttrs('LNB / спутник Unicable','Unicable LNB / satellite','Unicable LNB / satelit')}>${subtitleUiTriText('LNB / спутник Unicable','Unicable LNB / satellite','Unicable LNB / satelit')}</label><small class="field-help" ${subtitleUiTriAttrs('Выберите вход спутника на мультисвитче (LNB 1–4).','Select the satellite input on the multiswitch (LNB 1–4).','Odaberite satelitski ulaz na multiswitchu (LNB 1–4).')}>${subtitleUiTriText('Выберите вход спутника на мультисвитче (LNB 1–4).','Select the satellite input on the multiswitch (LNB 1–4).','Odaberite satelitski ulaz na multiswitchu (LNB 1–4).')}</small><select id="satUnicablePosition" onchange="updateSatelliteSignal()">${unicablePositionOptions('en50607',0)}</select></div>
      <div class="sat-field sat-satellite-only sat-unicable-field" style="display:none"><label>PIN (-1 = off)</label><input id="satUnicablePin" type="number" min="-1" max="255" value="-1" onchange="updateSatelliteSignal()" /></div>
      <div class="sat-field sat-satellite-only"><label>LNB LOF1, MHz</label><input id="satLof1" type="number" value="9750" onchange="updateSatelliteSignal()" /></div>
      <div class="sat-field sat-satellite-only"><label>LNB LOF2, MHz</label><input id="satLof2" type="number" value="10600" onchange="updateSatelliteSignal()" /></div>
      <div class="sat-field sat-satellite-only"><label>LNB SLOF, MHz</label><input id="satSlof" type="number" value="11700" onchange="updateSatelliteSignal()" /></div>
      <div class="sat-field"><label id="satStreamIdLabel">ISI / Stream ID</label><input id="satStreamId" type="number" min="-1" max="255" value="-1" onchange="updateSatelliteSignal()" /></div>
      <div class="sat-field wide"><label>Сканирование</label><div class="checkbox-inline"><input id="satHoldLock" type="checkbox" checked /><span>Удерживать LOCK</span></div></div>
    </div>
    <div id="satDeviceInfo" class="sat-scan-status" style="margin-top:8px">Поиск DVB frontend...</div>
    <div id="satDriverModeHint" class="sat-scan-status sat-satellite-only" style="margin-top:4px"></div>
    <div id="satDvbInfo" class="sat-scan-status" style="margin-top:4px">Проверка native Linux DVB...</div>
    <div class="cam-panel">
      <div class="cam-head"><strong>CAM clients / Newcamd</strong><button id="satCamRefresh" class="button-secondary" type="button" onclick="refreshCamClients()">Refresh</button></div>
      <div id="satCamClients" class="cam-list"><div class="cam-empty">Loading CAM clients...</div></div>
      <div class="cam-select"><div class="sat-field"><label>CAM for scrambled channels</label><select id="satCamClientSelect"><option value="">Do not use CAM / FTA</option></select></div><small>Пользователи Newcamd из OSCam-mini появляются здесь автоматически. Ручные CAM-клиенты можно настроить в System / Newcamd.</small></div>
    </div>
    <div class="sat-actions">
      <button id="satScanButton" class="button-primary" onclick="startSatelliteScan()">Сканировать каналы</button>
      <span id="satScanStatus" class="sat-scan-status">Найдено: <span id="satFoundCount">0</span></span>
    </div>
    <div class="sat-actions sat-satellite-only" style="margin-top:8px;align-items:center;flex-wrap:wrap">
      <button id="satDiscoverButton" class="button-secondary" type="button" onclick="discoverSatelliteLnbs()">
        ${subtitleUiTriText('Найти подключённые LNB','Discover connected LNBs','Otkrij povezane LNB-ove')}
      </button>
      <button id="satDiscoverCancel" class="button-secondary" type="button" style="display:none" onclick="cancelSatelliteDiscovery()">
        ${subtitleUiTriText('Остановить','Stop','Zaustavi')}
      </button>
      <span id="satDiscoverStatus" class="sat-scan-status">${subtitleUiTriText('Только свободный frontend. Работающие потоки не прерываются.','Free frontend only. Active streams will not be interrupted.','Samo slobodan frontend. Aktivni tokovi se ne prekidaju.')}</span>
    </div>
    <div id="satDiscoverResults" class="sat-services sat-satellite-only" style="margin-top:6px"></div>
    <div id="satServices" class="sat-services"><div class="sat-empty">Нажмите «Сканировать каналы».</div></div>
    <div class="sat-output">
      <div class="sat-field"><label>Выходной протокол</label><select id="satOutputType" onchange="updateSatelliteOutputHints(true)">${outputTypeOptions('udp-vbr')}</select></div>
      <div id="satOutputModeRow" class="sat-field" style="display:none"><label>SRT режим</label><select id="satOutputMode" onchange="updateSatelliteOutputHints(true)"><option value="listener">Listener</option><option value="caller">Caller</option></select></div>
      <div class="sat-field"><label id="satOutputHostLabel">Multicast / IP</label><input id="satOutputHost" value="239.255.10.1" /></div>
      <div class="sat-field"><label id="satOutputPortLabel">Первый UDP порт</label><input id="satBasePort" type="number" min="1" max="65535" value="5000" /></div>
      <div class="sat-field"><label>CBR</label><div class="checkbox-inline"><input id="satCbr" type="checkbox" onchange="updateSatelliteOutputHints(false)" /><span>Формировать CBR MPEG-TS</span></div></div>
      <div class="sat-field"><label>CBR bitrate, кбит/с</label><input id="satTargetBitrate" type="number" min="500" max="100000" value="12000" disabled /></div>
      <div id="satSrtOptions" style="display:none">
        <div class="sat-field"><label>SRT latency, ms</label><input id="satSrtLatency" type="number" min="20" max="60000" value="120" /></div>
        <div class="sat-field"><label>SRT AES key</label><select id="satSrtPbKeyLen"><option value="16">AES-128</option><option value="24">AES-192</option><option value="32">AES-256</option></select></div>
        <div class="sat-field"><label>SRT Stream ID</label><input id="satSrtStreamId" placeholder="optional" /></div>
        <div class="sat-field"><label>SRT Passphrase</label><input id="satSrtPassphrase" type="password" autocomplete="new-password" placeholder="10–79 chars, optional" /></div>
      </div>
      <div class="sat-field"><label>Выходной интерфейс</label><select id="satOutputInterface"><option value="">Авто (системный маршрут)</option>${(state.interfaces||[]).map(i=>`<option value="${satEscape(i.address)}">${satEscape(i.name)} (${satEscape(i.address)})</option>`).join('')}</select></div>
      <div class="sat-field wide"><label>Режим каналов транспондера</label><select id="satActivationMode" onchange="const a=document.getElementById('satAutoStart');if(a){a.disabled=this.value==='ondemand';if(this.value==='ondemand')a.checked=false;}"><option value="online">Online</option><option value="ondemand">OnDemand</option></select><small>Глобально для всех выбранных каналов. OnDemand запускает поток и CAM только при HTTP/HLS клиенте; UDP/RTP/SRT/RTSP/RTMP не могут определить пассивного получателя.</small></div>
      <div class="sat-field wide"><label>Автозапуск</label><div class="checkbox-inline"><input id="satAutoStart" type="checkbox" /><span>Запускать созданные каналы после перезапуска</span></div></div>
    </div>
    <div class="modal-actions">
      <button class="button-secondary" onclick="closeModal()">Отмена</button>
      ${editing&&editGroup?`<button id="satSaveTransponderButton" class="button-primary" type="button" onclick="saveExistingTransponderTune()">${editingTerrestrial?tileLayoutText(
           'Сохранить параметры MUX','Save multiplex settings',
           'Spremi postavke multipleksa','Multiplex-Einstellungen speichern'):
           subtitleUiTriText('Сохранить параметры TP','Save transponder settings','Spremi postavke transpondera')}</button>`:''}
      <button id="satSaveButton" class="button-secondary" onclick="saveSelectedSatelliteChannels()">${subtitleUiTriText('Сохранить найденные каналы','Save found channels','Spremi pronađene kanale')}</button>
    </div>
  `);
  document.getElementById('modalContent').classList.add('satellite-modal');
  updateHeaderHeight();
  document.getElementById('modal').classList.add('satellite-open');
  // Do not probe the default adapter while the selected transponder is
  // waiting for adapter metadata and form tuning parameters.
  transponderScanPreparing=!!initialTransponderTune;
  // V602: reception mode must be selected before filtering /api/dvb-adapters.
  // Otherwise a terrestrial-only frontend disappears from the adapter list
  // when the shared editor initially defaults to DVB-S2.
  if(initialTransponderTune){
    const reception=document.getElementById('satReceptionType');
    if(reception)reception.value=['dvb-t','dvb-t2'].includes(
      initialTransponderTune.delivery_system)?'terrestrial':'satellite';
  }
  setDvbReceptionMode(false);
  updateSatelliteUnicableUi(false);
  updateSatelliteOutputHints(false);
  if(initialTransponderTune){
    loadSatelliteAdapters(true,initialTransponderTune).then(()=>{
      if(modalGeneration!==satelliteModalGeneration ||
         !document.getElementById('satFrequency'))return; // Closed/replaced.
      if(!applyTransponderScanTune(initialTransponderTune)){
        uiError(subtitleUiTriText(
          'Невозможно выбрать тюнер указанного транспондера',
          'Cannot select the requested transponder frontend',
          'Nije moguće odabrati tuner odabranog transpondera'));
        return;
      }
      if(editing) {
        document.getElementById('satAdapter').disabled=true;
        document.getElementById('satFrontend').disabled=true;
        document.getElementById('satReceptionType').disabled=true;
        const title=document.getElementById('satAddTitle');
        if(title) {
          title.setAttribute('data-ui-ru','Редактирование транспондера — DVB-S/S2');
          title.setAttribute('data-ui-en','Edit transponder — DVB-S/S2');
          title.setAttribute('data-ui-hr','Uredi transponder — DVB-S/S2');
          if(editingTerrestrial){
            title.setAttribute('data-ui-ru','Редактирование мультиплекса — DVB-T/T2');
            title.setAttribute('data-ui-en','Edit multiplex — DVB-T/T2');
            title.setAttribute('data-ui-hr','Uredi multipleks — DVB-T/T2');
            title.setAttribute('data-ui-de','Multiplex bearbeiten — DVB-T/T2');
          }
          title.textContent=editingTerrestrial?tileLayoutText(
            'Редактирование мультиплекса — DVB-T/T2','Edit multiplex — DVB-T/T2',
            'Uredi multipleks — DVB-T/T2','Multiplex bearbeiten — DVB-T/T2'):
            subtitleUiTriText('Редактирование транспондера — DVB-S/S2',
              'Edit transponder — DVB-S/S2','Uredi transponder — DVB-S/S2');
        }
      }
      scheduleSatelliteSignalPolling();
    }).catch(error=>uiError(error?.message||String(error)))
      .finally(()=>{
        if(modalGeneration===satelliteModalGeneration)
          transponderScanPreparing=false;
      });
  }else{
    loadSatelliteAdapters();
    scheduleSatelliteSignalPolling();
  }
}

function openStreamModal() {
  openStreamForm({
    id: 'stream-' + Date.now(),
    name:'', input_uri:'', backup_input_uri:'', backup_input_type:'url', backup_file_loop:false, output_type:'udp-cbr', output_mode:'listener', output_host:'127.0.0.1', output_port:1234,
    interface_address:'', input_interface_address:'', input_mode:'auto', srt_input_latency_ms:120, srt_input_passphrase:'', srt_input_streamid:'', srt_input_pbkeylen:16, srt_output_latency_ms:120, srt_output_passphrase:'', srt_output_streamid:'', srt_output_pbkeylen:16, hls_access_key_mode:'none', hls_access_key_name:'Authorization', hls_access_key_value:'', hls_user_agent:'Mozilla/5.0 DVBStreamer5', conditional_access_client:'', test_pattern:false, activation_mode:'online', auto_start:false, remap_enabled:false, cbr:true, target_bitrate:2000000, transcode_enabled:false, transcode_resolution:'1920x1080', transcode_video_codec:'h264', transcode_video_encoder:'auto', transcode_video_decoder:'auto', transcode_video_bitrate:6000000, transcode_fps:25, transcode_deinterlace:true, transcode_deinterlace_mode:'legacy', transcode_multibitrate_enabled:false, hls_segment_duration:0, hls_segment_count:0, hls_archive_enabled:false, hls_archive_hours:24, hls_archive_path:'/var/lib/dvbstreamer5/archive', hls_container:'mpegts', hls_encryption:'none', hls_encryption_key_uri:'key.bin', hls_encryption_key_hex:'', transcode_audio_codec:'aac', transcode_audio_bitrate:192000,
    audio_pid:0, input_audio_pid:0, video_pid:0, input_service_id:0, service_id:1, service_name:'', service_provider:'', epg_enabled:false, epg_days:3, additional_outputs:[]
  });
}
function outputTypeOptions(selected) {
  const options = [
    ['udp-vbr', 'UDP MPEG-TS VBR'],
    ['udp-cbr', 'UDP MPEG-TS CBR'],
    ['rtp', 'RTP MPEG-TS'],
    ['srt', 'SRT'],
    ['http', 'HTTP TS'],
    ['hls', 'HLS'],
    ['rtsp', 'RTSP Push'],
    ['rtmp', 'RTMP Push'],
    ['youtube', 'YouTube']
  ];
  return options.map(([value, label]) => `<option value="${value}" ${selected===value?'selected':''}>${label}</option>`).join('');
}
function outputInterfaceOptions(selected, inheritLabel='Как основной') {
  const selectedValue = String(selected || '');
  const options = [`<option value="" ${selectedValue ? '' : 'selected'}>${inheritLabel}</option>`];
  (state.interfaces || []).forEach(iface => {
    const address = String(iface.address || '');
    if (!address) return;
    const label = `${String(iface.name || '')}${address ? ` (${address})` : ''}`;
    options.push(`<option value="${escapeHtmlValue(address)}" ${address===selectedValue?'selected':''}>${escapeHtmlValue(label)}</option>`);
  });
  return options.join('');
}
function renderOutputRows(outputs, links=[], startIndex=0) {
  return outputs.map((output, offset) => {
    const index = startIndex + offset;
    const type = normalizedOutputType(output);
    const link = advertisedOutputLink(links[index]);
    const interfaceAddress = String(output.interface_address || '');
    const autoHost = outputHostIsAuto(output.output_host);
    return `
      <div class="output-row" data-output-index="${index}">
        <div class="form-row"><label>${index === 0 ? 'Основной формат' : 'Доп. формат'}</label><select data-output-field="output_type" onchange="updateOutputHints()">${outputTypeOptions(type)}</select></div>
        <div class="form-row"><label>SRT режим</label><select data-output-field="output_mode" onchange="updateOutputHints()"><option value="listener" ${(!output.output_mode || output.output_mode==='listener')?'selected':''}>Listener</option><option value="caller" ${output.output_mode==='caller'?'selected':''}>Caller</option></select></div>
        <div class="form-row"><label data-output-host-label>Адрес выхода</label><input data-output-field="output_host" value="${escapeHtmlValue(output.output_host||'239.0.0.1')}" placeholder="239.0.0.1" oninput="markOutputHostManual(this)" /></div>
        <div class="form-row full" data-output-auto-host-row style="grid-column:1/-1;display:none"><label><input type="checkbox" data-output-auto-host ${autoHost?'checked':''} onchange="toggleOutputAutoHost(this)" /> ${uiBiText('Авто: IP/домен входа в админку','Auto: admin login IP/domain')}</label></div>
        <div class="form-row"><label data-output-port-label>Порт</label><input data-output-field="output_port" type="number" min="1" max="65535" value="${output.output_port||1234}" placeholder="1234" /></div>
        <div class="form-row"><label>Интерфейс</label><select data-output-field="interface_address" onchange="outputInterfaceChanged(this)" ${index === 0 ? 'disabled' : ''}>${outputInterfaceOptions(interfaceAddress, index === 0 ? 'Основной интерфейс' : 'Как основной')}</select></div>
        <div class="srt-output-options form-row full" style="grid-column:1/-1;display:${type==='srt'?'grid':'none'};grid-template-columns:repeat(4,minmax(120px,1fr));gap:8px">
          <div><label>SRT latency, ms</label><input data-output-field="srt_latency_ms" type="number" min="20" max="60000" value="${Number(output.srt_latency_ms||120)}" /></div>
          <div><label>AES key</label><select data-output-field="srt_pbkeylen"><option value="16" ${Number(output.srt_pbkeylen||16)===16?'selected':''}>AES-128</option><option value="24" ${Number(output.srt_pbkeylen)===24?'selected':''}>AES-192</option><option value="32" ${Number(output.srt_pbkeylen)===32?'selected':''}>AES-256</option></select></div>
          <div><label>Stream ID</label><input data-output-field="srt_streamid" value="${escapeHtmlValue(output.srt_streamid||'')}" placeholder="optional" /></div>
          <div><label>Passphrase</label><input data-output-field="srt_passphrase" type="password" value="${escapeHtmlValue(output.srt_passphrase||'')}" autocomplete="new-password" placeholder="10–79 chars, optional" /></div>
        </div>
        <button class="remove-output" type="button" onclick="removeStreamOutput(this)" ${index === 0 ? 'disabled' : ''}>×</button>
        <div class="form-row full" style="grid-column:1/-1"><label>URL для плеера</label><input readonly value="${escapeHtmlValue(link)}" placeholder="Ссылка появится после сохранения" /></div>
      </div>
    `;
  }).join('');
}
function renumberOutputRows() {
  document.querySelectorAll('.output-row').forEach((row, index) => {
    row.dataset.outputIndex = index;
    const label = row.querySelector('label');
    if (label) label.textContent = index === 0 ? 'Основной формат' : 'Доп. формат';
    const remove = row.querySelector('.remove-output');
    if (remove) remove.disabled = index === 0;
  });
}
function addStreamOutput() {
  const list = document.getElementById('streamOutputs');
  if (!list) return;
  const index = list.querySelectorAll('.output-row').length;
  // New HLS listener starts in automatic link-host mode; existing outputs
  // and manually supplied multicast/DNS/IP addresses remain untouched.
  list.insertAdjacentHTML('beforeend', renderOutputRows([{output_type:'hls', output_mode:'listener', output_host:'0.0.0.0', output_port:state.http_port || 9000, interface_address:'', cbr:document.getElementById('streamCbr')?.checked}], [], index));
  updateOutputHints();
}
function removeStreamOutput(button) {
  const row = button.closest('.output-row');
  if (!row || Number(row.dataset.outputIndex || 0) === 0) return;
  row.remove();
  renumberOutputRows();
  updateOutputHints();
}
function collectOutputRows() {
  const rows = [...document.querySelectorAll('.output-row')];
  return rows.map(row => {
    const value = field => row.querySelector(`[data-output-field="${field}"]`)?.value || '';
    return {
      output_type: value('output_type') || 'udp-cbr',
      output_mode: value('output_mode') || 'listener',
      output_host: value('output_host') || '127.0.0.1',
      output_port: Number(value('output_port') || 1234),
      interface_address: value('interface_address'),
      srt_latency_ms: Math.max(20, Math.min(60000, Number(value('srt_latency_ms') || 120))),
      srt_passphrase: value('srt_passphrase'),
      srt_streamid: value('srt_streamid'),
      srt_pbkeylen: Number(value('srt_pbkeylen') || 16)
    };
  });
}
function formatBackupFileSize(bytes) {
  const value = Number(bytes || 0);
  if (value < 1024) return `${value} B`;
  if (value < 1024 * 1024) return `${(value / 1024).toFixed(1)} KB`;
  if (value < 1024 * 1024 * 1024) return `${(value / 1024 / 1024).toFixed(1)} MB`;
  return `${(value / 1024 / 1024 / 1024).toFixed(2)} GB`;
}
function toggleBackupFileLibrary() {
  document.getElementById('streamBackupLibrary')?.classList.toggle('open');
}
function selectUploadedBackupFile(path, name) {
  const backupInput = document.getElementById('streamBackupInput');
  const typeSelect = document.getElementById('streamBackupInputType');
  const status = document.getElementById('streamBackupUploadStatus');
  if (typeSelect) typeSelect.value = 'file';
  if (backupInput) backupInput.value = path || '';
  if (status) status.textContent = name ? `Выбран файл: ${name}` : '';
  document.getElementById('streamBackupLibrary')?.classList.remove('open');
  updateBackupInputMode();
}
function loadUploadedBackupFiles() {
  const menu = document.getElementById('streamBackupLibraryMenu');
  const button = document.getElementById('streamBackupLibraryButton');
  if (!menu) return;
  menu.textContent = '';
  const loading = document.createElement('div');
  loading.className = 'backup-library-empty';
  loading.textContent = 'Загрузка списка...';
  menu.appendChild(loading);
  fetch('/api/backup-files').then(r=>r.json()).then(result=>{
    menu.textContent = '';
    const files = Array.isArray(result.files) ? result.files : [];
    if (!files.length) {
      const empty = document.createElement('div');
      empty.className = 'backup-library-empty';
      empty.textContent = result.error || 'Загруженных файлов нет';
      menu.appendChild(empty);
      if (button) button.textContent = 'Выбрать ранее загруженный файл';
      return;
    }
    files.forEach(file=>{
      const row = document.createElement('div');
      row.className = 'backup-library-item';
      const select = document.createElement('button');
      select.type = 'button';
      select.className = 'backup-library-select';
      select.textContent = `${file.name} (${formatBackupFileSize(file.size)})`;
      select.title = file.path || file.name;
      select.onclick = ()=>selectUploadedBackupFile(file.path, file.name);
      const remove = document.createElement('button');
      remove.type = 'button';
      remove.className = 'backup-library-delete';
      remove.textContent = '×';
      remove.title = `Удалить ${file.name}`;
      remove.onclick = event=>{event.stopPropagation(); deleteUploadedBackupFile(file);};
      row.append(select, remove);
      menu.appendChild(row);
    });
  }).catch(()=>{
    menu.textContent = '';
    const error = document.createElement('div');
    error.className = 'backup-library-empty';
    error.textContent = 'Не удалось загрузить список файлов';
    menu.appendChild(error);
  });
}
function deleteUploadedBackupFile(file) {
  if (!file?.name || !confirm(`Удалить файл «${file.name}»?`)) return;
  fetch('/api/delete-backup-file', {
    method:'POST',
    headers:{'Content-Type':'application/json'},
    body:JSON.stringify({name:file.name})
  }).then(r=>r.json()).then(result=>{
    if (result.result !== 'ok') throw new Error(result.error || 'Не удалось удалить файл');
    const backupInput = document.getElementById('streamBackupInput');
    const status = document.getElementById('streamBackupUploadStatus');
    if (backupInput && (backupInput.value === file.path || backupInput.value.endsWith('/' + file.name) || backupInput.value.endsWith('\\\\' + file.name))) {
      backupInput.value = '';
      if (status) status.textContent = 'Выбранный файл удалён';
    }
    loadUploadedBackupFiles();
  }).catch(error=>alert(error.message || 'Ошибка удаления файла'));
}
function updateBackupInputMode() {
  const type = document.getElementById('streamBackupInputType')?.value || 'url';
  const pathInput = document.getElementById('streamBackupInput');
  const fileRow = document.getElementById('streamBackupFileRow');
  const library = document.getElementById('streamBackupLibrary');
  const loopRow = document.getElementById('streamBackupFileLoopRow');
  if (pathInput) {
    pathInput.placeholder = type === 'file'
      ? '/path/to/replacement.ts или загрузите файл ниже'
      : 'http://192.168.1.2/...';
  }
  if (fileRow) fileRow.style.display = type === 'file' ? '' : 'none';
  if (library) library.style.display = type === 'file' ? '' : 'none';
  if (loopRow) loopRow.style.display = type === 'file' ? '' : 'none';
}
function uploadBackupReplacementFile(streamId, input) {
  const file = input?.files?.[0];
  const status = document.getElementById('streamBackupUploadStatus');
  const backupInput = document.getElementById('streamBackupInput');
  const typeSelect = document.getElementById('streamBackupInputType');
  if (!file || !backupInput) return;
  if (typeSelect) typeSelect.value = 'file';
  updateBackupInputMode();
  if (status) status.textContent = 'Загрузка...';
  fetch(`/api/upload-backup-file?stream_id=${encodeURIComponent(streamId)}&filename=${encodeURIComponent(file.name)}`, {
    method:'POST',
    headers:{'Content-Type':'application/octet-stream'},
    body:file
  }).then(r=>r.json()).then(result=>{
    if (result.path) {
      backupInput.value = result.path;
      if (status) status.textContent = `Файл загружен: ${result.filename || file.name}`;
      loadUploadedBackupFiles();
    } else {
      if (status) status.textContent = result.error || 'Не удалось загрузить файл';
    }
  }).catch(()=>{
    if (status) status.textContent = 'Ошибка загрузки файла';
  });
}
function updateInputModeVisibility() {
  const mode = document.getElementById('streamInputMode');
  const srtRow = document.getElementById('streamSrtInputRow');
  const isSrt = mode?.value === 'caller' || mode?.value === 'listener' || String(document.getElementById('streamInput')?.value || '').toLowerCase().startsWith('srt://');
  if (srtRow) srtRow.style.display = isSrt ? '' : 'none';
  updateIpSourcePcrVisibility();
}

function streamEcmUiText(ru,en,hr,de) {
  return language === 'ru' ? ru : language === 'hr' ? hr : language === 'de' ? de : en;
}
function streamCaModeFor(stream={}) {
  if (Number.isInteger(stream.hardware_ci_device) && stream.hardware_ci_device>=0) return 'hardwareci';
  const input = String(stream.input_uri || '').trim().toLowerCase();
  if (stream.ci_plus_input === true || input.startsWith('vdr://')) return 'ciplus';
  if (String(stream.conditional_access_client || '').trim()) return 'icam';
  return 'fta';
}
function parseVdrCiPlusUri(value='') {
  const result = {host:'127.0.0.1', port:3000, channel:''};
  const input = String(value || '').trim();
  if (!input.toLowerCase().startsWith('vdr://')) return result;
  const rest = input.slice(6).split('#', 1)[0];
  const slash = rest.indexOf('/');
  if (slash <= 0) return result;
  const authority = rest.slice(0, slash);
  result.channel = rest.slice(slash + 1).replace(/^TS\//i, '');
  if (authority.startsWith('[')) {
    const close = authority.indexOf(']');
    if (close > 0) {
      result.host = authority.slice(0, close + 1);
      if (authority[close + 1] === ':') {
        const parsed = Number(authority.slice(close + 2));
        if (Number.isInteger(parsed) && parsed > 0 && parsed <= 65535) result.port = parsed;
      }
    }
  } else {
    const colon = authority.lastIndexOf(':');
    if (colon > 0 && authority.indexOf(':') === colon) {
      result.host = authority.slice(0, colon);
      const parsed = Number(authority.slice(colon + 1));
      if (Number.isInteger(parsed) && parsed > 0 && parsed <= 65535) result.port = parsed;
    } else if (authority) {
      result.host = authority;
    }
  }
  return result;
}
function buildVdrCiPlusUri(host, port, channel) {
  const cleanHost = String(host || '').trim();
  const cleanChannel = String(channel || '').trim().replace(/^\/+/, '').replace(/^TS\//i, '');
  const cleanPort = Math.max(1, Math.min(65535, Number(port || 3000)));
  if (!cleanHost || !cleanChannel) return '';
  return `vdr://${cleanHost}:${cleanPort}/${cleanChannel}`;
}
function updateVdrCiPlusPreview() {
  const preview = document.getElementById('streamVdrCiPlusPreview');
  const input = document.getElementById('streamInput');
  const mode = document.getElementById('streamCaMode')?.value || 'fta';
  if (mode !== 'ciplus') {
    if (preview) preview.textContent = '';
    return;
  }
  const uri = buildVdrCiPlusUri(
    document.getElementById('streamVdrHost')?.value,
    document.getElementById('streamVdrPort')?.value,
    document.getElementById('streamVdrChannel')?.value
  );
  if (preview) preview.textContent = uri ? `Источник: ${uri}` : 'Укажите VDR host и канал.';
  if (input && uri) input.value = uri;
}
function updateStreamCaEngine() {
  const requested = document.getElementById('streamCaEngine')?.value || 'newcamd';
  const select = document.getElementById('streamConditionalAccessClient');
  if (!select) return;
  const current = select.value;
  const matches = camClientsForUi().filter(client =>
    String(client.backend_id || 'newcamd') === requested);
  select.innerHTML = matches.length
    ? matches.map(client => `<option value="${satEscape(client.id)}">${satEscape(camClientSummary(client.id) || client.id)}</option>`).join('')
    : '<option value="">No configured CAM client for this engine</option>';
  if (matches.some(client => String(client.id) === current)) select.value = current;
  const ecmRow = document.getElementById('streamEcmPidRow');
  if (ecmRow) ecmRow.style.display = requested === 'tsdecrypt' &&
    document.getElementById('streamCaMode')?.value === 'icam' ? '' : 'none';
}
function updateStreamCaMode() {
  const caMode = document.getElementById('streamCaMode')?.value || 'fta';
  const camRow = document.getElementById('streamCamRow');
  const ciPlusRow = document.getElementById('streamCiPlusRow');
  const input = document.getElementById('streamInput');
  const inputMode = document.getElementById('streamInputMode');
  if (camRow) camRow.style.display = caMode === 'icam' ? '' : 'none';
  const hardwareRow=document.getElementById('streamHardwareCiRow');if(hardwareRow)hardwareRow.style.display=caMode==='hardwareci'?'':'none';
  if (ciPlusRow) ciPlusRow.style.display = caMode === 'ciplus' ? '' : 'none';
  if (input) input.readOnly = caMode === 'ciplus';
  if (inputMode) {
    if (caMode === 'ciplus') inputMode.value = 'vdr';
    else if (inputMode.value === 'vdr') inputMode.value = 'auto';
  }
  updateVdrCiPlusPreview();
  updateInputModeVisibility();
  updateStreamCaEngine();
}
function parseDvbTunerUri(value='') {
  const result = {
    adapter:0, frontend:0, frequency_mhz:11727, symbol_rate:27500, bandwidth_hz:8000000,
    polarity:'H', delivery_system:'dvb-s2', modulation:'auto', fec:'auto',
    diseqc_source:-1, lnb_lof1_khz:9750000, lnb_lof2_khz:10600000,
    lnb_slof_khz:11700000, unicable_mode:'none', unicable_user_band:-1,
    unicable_frequency_khz:0, unicable_position:0, unicable_pin:-1, stream_id:-1,
    satellite_name:'', jitter_ms:0
  };
  const input = String(value || '').trim();
  if (!input.toLowerCase().startsWith('dvb://')) return result;
  if (input.toLowerCase().startsWith('dvb://terrestrial')) {result.delivery_system='dvb-t2';result.frequency_mhz=666;}
  const q = input.indexOf('?');
  if (q < 0) return result;
  const params = new URLSearchParams(input.slice(q + 1));
  result.satellite_name = (params.get('satellite_name') || '').slice(0,80);
  const num = (key, fallback) => {
    const raw = params.get(key);
    if (raw === null || raw === '') return fallback;
    const v = Number(raw);
    return Number.isFinite(v) ? v : fallback;
  };
  result.adapter = num('adapter', result.adapter);
  result.frontend = num('frontend', result.frontend);
  result.frequency_mhz = num('frequency_khz', result.frequency_mhz * 1000) / 1000;
  result.symbol_rate = num('symbol_rate', result.symbol_rate);
  result.bandwidth_hz = num('bandwidth_hz', result.bandwidth_hz);
  result.polarity = params.get('polarity') || result.polarity;
  result.delivery_system = params.get('delivery_system') || result.delivery_system;
  result.modulation = params.get('modulation') || result.modulation;
  result.fec = params.get('fec') || result.fec;
  result.diseqc_source = num('diseqc_source', result.diseqc_source);
  result.lnb_lof1_khz = num('lnb_lof1_khz', result.lnb_lof1_khz);
  result.lnb_lof2_khz = num('lnb_lof2_khz', result.lnb_lof2_khz);
  result.lnb_slof_khz = num('lnb_slof_khz', result.lnb_slof_khz);
  result.unicable_mode = params.get('unicable_mode') || result.unicable_mode;
  result.unicable_user_band = num('unicable_user_band', result.unicable_user_band);
  result.unicable_frequency_khz = num('unicable_frequency_khz', result.unicable_frequency_khz);
  result.unicable_position = num('unicable_position', result.unicable_position);
  result.unicable_pin = num('unicable_pin', result.unicable_pin);
  result.stream_id = num('stream_id', result.stream_id);
  result.jitter_ms = num('jitter_ms', 0);
  return result;
}
function updateDvbTunerVisibility() {
  const input = document.getElementById('streamInput');
  const panel = document.getElementById('streamDvbTunerPanel');
  if (panel) panel.style.display = String(input?.value || '').toLowerCase().startsWith('dvb://') ? '' : 'none';
  updateDvbInputSystemUi();
}
function updateDvbInputSystemUi() {
  const delivery = document.getElementById('streamDvbDelivery')?.value || 'dvb-s2';
  const terrestrial = delivery === 'dvb-t' || delivery === 'dvb-t2';
  document.querySelectorAll('.stream-dvb-satellite-only').forEach(el=>el.style.display=terrestrial?'none':'');
  document.querySelectorAll('.stream-dvb-terrestrial-only').forEach(el=>el.style.display=terrestrial?'':'none');
  const modulation=document.getElementById('streamDvbModulation');
  if (modulation) {
    for (const option of modulation.options)
      option.disabled=terrestrial
        ? !['auto','qpsk','qam16','qam64','qam256'].includes(option.value)
        : !['auto','qpsk','8psk','16apsk','32apsk'].includes(option.value);
    if (modulation.selectedOptions[0]?.disabled)modulation.value='auto';
  }
  const frequency=document.getElementById('streamDvbFrequency');
  if (frequency) {
    frequency.min=terrestrial?'42':'900';frequency.max=terrestrial?'1002':'14000';
    if (Number(frequency.value)<Number(frequency.min)||Number(frequency.value)>Number(frequency.max))
      frequency.value=terrestrial?'666':'11727';
  }
  const id=document.getElementById('streamDvbStreamId');
  if (id) {
    id.disabled=delivery==='dvb-t';
    if (id.disabled)id.value='-1';
  }
  const label=document.getElementById('streamDvbStreamIdLabel');
  if (label)label.textContent=terrestrial?'PLP ID (DVB-T2)':'ISI / Stream ID';
  updateDvbUnicableFields();
}
function updateDvbUnicableFields() {
  const mode = document.getElementById('streamDvbUnicableMode')?.value || 'none';
  const row = document.getElementById('streamDvbUnicableFields');
  if (row) row.style.display = mode === 'none' || ['dvb-t','dvb-t2'].includes(document.getElementById('streamDvbDelivery')?.value) ? 'none' : 'grid';
  refreshUnicablePositionSelect(document.getElementById('streamDvbUnicablePosition'), mode);
  const diseqc = document.getElementById('streamDvbDiseqc');
  if (diseqc) diseqc.disabled = mode !== 'none'; // Legacy switch only; retain its stored value.
}
function rebuildDvbInputUriFromFields() {
  const input = document.getElementById('streamInput');
  if (!input || !String(input.value || '').toLowerCase().startsWith('dvb://')) return;
  const q = input.value.indexOf('?');
  const delivery = document.getElementById('streamDvbDelivery')?.value || 'dvb-s2';
  const terrestrial = delivery === 'dvb-t' || delivery === 'dvb-t2';
  const base = terrestrial ? 'dvb://terrestrial' : 'dvb://satellite';
  const params = new URLSearchParams(q >= 0 ? input.value.slice(q + 1) : '');
  const set = (key, value) => params.set(key, String(value));
  set('adapter', Number(document.getElementById('streamDvbAdapter')?.value || 0));
  set('frontend', Number(document.getElementById('streamDvbFrontend')?.value || 0));
  set('frequency_khz', Math.round(Number(document.getElementById('streamDvbFrequency')?.value || 0) * 1000));
  set('symbol_rate', Number(document.getElementById('streamDvbSymbolRate')?.value || 27500));
  set('polarity', document.getElementById('streamDvbPolarity')?.value || 'H');
  set('delivery_system', document.getElementById('streamDvbDelivery')?.value || 'dvb-s2');
  set('modulation', document.getElementById('streamDvbModulation')?.value || 'auto');
  set('fec', document.getElementById('streamDvbFec')?.value || 'auto');
  set('diseqc_source', Number(document.getElementById('streamDvbDiseqc')?.value ?? -1));
  set('lnb_lof1_khz', Number(document.getElementById('streamDvbLof1')?.value || 9750000));
  set('lnb_lof2_khz', Number(document.getElementById('streamDvbLof2')?.value || 10600000));
  set('lnb_slof_khz', Number(document.getElementById('streamDvbSlof')?.value || 11700000));
  set('unicable_mode', document.getElementById('streamDvbUnicableMode')?.value || 'none');
  set('unicable_user_band', Number(document.getElementById('streamDvbUb')?.value ?? -1));
  set('unicable_frequency_khz', Math.round(Number(document.getElementById('streamDvbUbFrequency')?.value || 0) * 1000));
  set('unicable_position', Number(document.getElementById('streamDvbUnicablePosition')?.value || 0));
  set('unicable_pin', Number(document.getElementById('streamDvbUnicablePin')?.value ?? -1));
  set('stream_id', Number(document.getElementById('streamDvbStreamId')?.value ?? -1));
  const jitterEnabled = document.getElementById('streamDvbJitterEnabled')?.checked === true;
  params.set('jitter_ms', jitterEnabled ? '100' : '0');
  const satelliteName=String(document.getElementById('streamDvbSatelliteName')?.value || '').trim().slice(0,80);
  if (satelliteName) params.set('satellite_name',satelliteName);
  else params.delete('satellite_name');
  if (terrestrial) {
    params.set('bandwidth_hz',String(Number(document.getElementById('streamDvbBandwidth')?.value||8000000)));
    for (const key of ['symbol_rate','polarity','fec','diseqc_source','lnb_lof1_khz',
      'lnb_lof2_khz','lnb_slof_khz','unicable_mode','unicable_user_band',
      'unicable_frequency_khz','unicable_position','unicable_pin'])params.delete(key);
    if (delivery==='dvb-t')params.set('stream_id','-1');
  } else params.delete('bandwidth_hz');
  input.value = base + '?' + params.toString();
}
function subtitleUiTriText(ru, en, hr) {
  return language === 'ru' ? ru : language === 'hr' ? hr : en;
}
function subtitleUiTriAttrs(ru, en, hr) {
  return 'data-ui-ru="' + uiEscapeAttr(ru) + '" data-ui-en="' +
    uiEscapeAttr(en) + '" data-ui-hr="' + uiEscapeAttr(hr) + '"';
}
function subtitleTrackName(code) {
  const names = {
    rus:['Русский','Russian','Ruski'],
    eng:['Английский','English','Engleski'],
    bel:['Белорусский','Belarusian','Bjeloruski'],
    ukr:['Украинский','Ukrainian','Ukrajinski'],
    pol:['Польский','Polish','Poljski'],
    deu:['Немецкий','German','Njemački'],
    ger:['Немецкий','German','Njemački'],
    fra:['Французский','French','Francuski'],
    fre:['Французский','French','Francuski'],
    spa:['Испанский','Spanish','Španjolski'],
    hrv:['Хорватский','Croatian','Hrvatski'],
    ita:['Итальянский','Italian','Talijanski'],
    tur:['Турецкий','Turkish','Turski'],
    ara:['Арабский','Arabic','Arapski']
  };
  const name = names[String(code || '').toLowerCase()];
  return name ? name[language === 'ru' ? 0 : language === 'hr' ? 2 : 1] : String(code || '');
}
function subtitleTrackOptionLabel(track) {
  const pid = Number(track.pid || 0);
  const code = String(track.language || '');
  const page = Number(track.composition_page_id || 0);
  return subtitleTrackName(code) + ' (' + code + ') · PID ' +
    '0x' + pid.toString(16).toUpperCase() + ' · page ' + page;
}
function updateDvbSubtitleLanguageControls() {
  // Keep discovery usable even when subtitle passthrough is disabled;
  // enabling it must not be necessary to see what the source broadcasts.
}
async function loadDvbSubtitleTracks(streamId, attempt=0) {
  const select = document.getElementById('streamDvbSubtitlesTrack');
  const status = document.getElementById('streamDvbSubtitleTracksStatus');
  if (!select || select.dataset.streamId !== String(streamId)) return;
  if (attempt === 0 && status) status.textContent = subtitleUiTriText(
    'Чтение дорожек из DVB PMT…','Reading subtitle tracks from DVB PMT…',
    'Čitanje titlova iz DVB PMT-a…');
  try {
    const data = await fetchJson(
      '/api/dvb-subtitles?stream_id=' + encodeURIComponent(streamId), {}, 10000);
    if (!select.isConnected || select.dataset.streamId !== String(streamId)) return;
    const tracks = Array.isArray(data.tracks) ? data.tracks : [];
    const existing = select.value || 'auto';
    const saved = select.dataset.savedTrack || 'auto';
    const userSelected = select.dataset.userSelected === '1';
    const savedLang = select.dataset.savedLanguage || 'auto';
    const option = (id,label) => {
      const element = document.createElement('option');
      element.value = id;
      element.textContent = label;
      return element;
    };
    select.replaceChildren(option('auto', subtitleUiTriText(
      'Авто — все передаваемые','Auto — all transmitted','Automatski — svi dostupni')));
    for (const track of tracks) {
      if (!/^([0-9]{1,4}):([a-z]{3}):([0-9]{1,5})$/.test(String(track.id||''))) continue;
      select.appendChild(option(track.id, subtitleTrackOptionLabel(track)));
    }
    let selected = userSelected ? existing : saved;
    if (!Array.from(select.options).some(item => item.value === selected))
      selected = userSelected ? 'auto' : saved;
    if (selected === 'auto' && saved === 'auto' && savedLang !== 'auto') {
      const match = tracks.find(item => item.language === savedLang);
      if (match) selected = match.id;
    }
    if (!Array.from(select.options).some(item => item.value === selected)) {
      if (saved !== 'auto') select.appendChild(option(saved,
        subtitleUiTriText('Сохранённая дорожка недоступна: ',
          'Saved track is unavailable: ','Spremljeni titl nije dostupan: ') + saved));
      selected = saved !== 'auto' ? saved : 'auto';
    }
    select.value = selected;
    if (status) {
      status.textContent = !data.active ? subtitleUiTriText(
        'Канал остановлен — запустите поток для определения DVB-субтитров.',
        'Stream stopped — start it to discover DVB subtitle tracks.',
        'Tok je zaustavljen — pokrenite ga za otkrivanje DVB titlova.') :
        !data.scanned ? subtitleUiTriText(
          'Ожидание PMT входного DVB…','Waiting for input DVB PMT…',
          'Čeka se ulazni DVB PMT…') :
        !tracks.length ? subtitleUiTriText(
          'В текущей PMT DVB-субтитров нет.','No DVB subtitle tracks in current PMT.',
          'U trenutnom PMT-u nema DVB titlova.') :
        subtitleUiTriText('Обнаружено дорожек: ','Detected tracks: ',
          'Pronađeno titlova: ') + tracks.length;
    }
    if (data.active && !data.scanned && attempt < 5)
      setTimeout(() => loadDvbSubtitleTracks(streamId, attempt+1), 2000);
  } catch (error) {
    if (status && select.isConnected) status.textContent = String(error.message || error);
  }
}
function refreshDvbSubtitleTracksFromForm() {
  const select = document.getElementById('streamDvbSubtitlesTrack');
  if (select?.dataset.streamId) void loadDvbSubtitleTracks(select.dataset.streamId);
}

// V326: read exact input/output PMT media codecs and audio track choices.
// Never guess source codecs from requested transcoder settings.
function streamMediaTracksSummary(tracks) {
  const media=Array.isArray(tracks)?tracks:[];
  const pick=kind=>media.filter(x=>x.kind===kind)
    .map(x=>String(x.codec||'?')+(x.language?' ('+subtitleTrackName(x.language)+')':'')+
         ' · PID '+x.pid);
  const video=pick('video'),audio=pick('audio');
  return subtitleUiTriText('Видео: ','Video: ','Video: ')+
    (video.length?video.join(', '):'—')+' · '+
    subtitleUiTriText('Аудио: ','Audio: ','Audio: ')+
    (audio.length?audio.join(', '):'—');
}
async function loadStreamMediaTracks(streamId,attempt=0){
  const select=document.getElementById('streamInputAudioPid');
  if(!select||select.dataset.streamId!==String(streamId))return;
  const status=document.getElementById('streamInputAudioStatus');
  try {
    const data=await fetchJson(
      '/api/media-tracks?stream_id='+encodeURIComponent(streamId),{},10000);
    if(!select.isConnected||select.dataset.streamId!==String(streamId))return;
    const tracks=(Array.isArray(data.input)?data.input:[])
      .filter(track=>track.kind==='audio'&&Number(track.pid)>0&&Number(track.pid)<8191);
    const existing=select.value||'0';
    const saved=select.dataset.savedPid||'0';
    const selected=select.dataset.userSelected==='1'?existing:saved;
    const option=(value,label)=>{
      const o=document.createElement('option');o.value=String(value);o.textContent=label;return o;
    };
    select.replaceChildren(option(0,subtitleUiTriText(
      'Авто — оригинальные дорожки','Auto — original audio tracks','Automatski — izvorni audio zapisi')));
    for(const track of tracks){
      const label=subtitleTrackName(track.language||'')+
        (track.language?' ('+track.language+')':'')+
        ' · '+track.codec+' · PID '+track.pid;
      select.append(option(track.pid,label));
    }
    if(selected!=='0'&&!Array.from(select.options).some(o=>o.value===selected))
      select.append(option(selected,subtitleUiTriText(
        'Сохранённый PID (пока не найден): ','Saved PID (not found yet): ',
        'Spremljeni PID (nije pronađen): ')+selected));
    select.value=selected;
    if(status)status.textContent=!data.active?subtitleUiTriText(
      'Канал остановлен — запустите плитку для чтения аудиодорожек.',
      'Channel stopped — start tile to read audio tracks.',
      'Kanal je zaustavljen — pokrenite ga za čitanje audio zapisa.') :
      !data.input_scanned?subtitleUiTriText(
      'Ожидание PMT входного потока…','Waiting for input PMT…','Čekanje ulaznog PMT-a…'):
      subtitleUiTriText('Обнаружено аудиодорожек: ','Detected audio tracks: ',
      'Pronađeno audio zapisa: ')+tracks.length;
    const input=document.getElementById('streamInputCodecs');
    const output=document.getElementById('streamOutputCodecs');
    if(input)input.textContent=data.input_scanned?
      streamMediaTracksSummary(data.input):subtitleUiTriText(
        'PMT пока не получена','PMT not received yet','PMT nije primljen');
    if(output)output.textContent=data.output_scanned?
      streamMediaTracksSummary(data.output):subtitleUiTriText(
        'PMT пока не получена','PMT not received yet','PMT nije primljen');
    if(data.active && (!data.input_scanned||!data.output_scanned) && attempt<5)
      setTimeout(()=>loadStreamMediaTracks(streamId,attempt+1),1800);
  }catch(e){
    if(select.isConnected&&status)
      status.textContent=String(e?.message||e);
  }
}
function refreshStreamMediaTracksFromForm(){
  const id=document.getElementById('streamInputAudioPid')?.dataset.streamId;
  if(id)void loadStreamMediaTracks(id);
}
function openStreamForm(stream) {
  const renderStreamForm = () => {
    const cbrProfile=decodeWisiCbrProfile(stream.target_bitrate);
    const cbrStartupOptions=[0,...Array.from({length:30},(_,i)=>(i+1)*500)]
      .map(ms=>`<option value="${ms}" ${cbrProfile.startupMs===ms?'selected':''}>${ms} ms</option>`).join('');
    const ifaceOptions = state.interfaces || [];
    const inputIfaceOptions = (state.input_interfaces && state.input_interfaces.length) ? state.input_interfaces : ifaceOptions;
    const outputOptions = ifaceOptions.map(i=>`<option value="${i.address}" ${i.address===stream.interface_address?'selected':''}>${i.name} (${i.address})</option>`).join('');
    const hasInputInterface = Object.prototype.hasOwnProperty.call(stream, 'input_interface_address');
    const selectedInputInterface = hasInputInterface ? (stream.input_interface_address || '') : (stream.interface_address || '');
    const inputOptions = inputIfaceOptions.map(i=>`<option value="${i.address}" ${i.address===selectedInputInterface?'selected':''}>${i.name} (${i.address})</option>`).join('');
    const outputs = outputConfigsForStream(stream);
    const outputType = normalizedOutputType(outputs[0] || stream);
    const links = Array.isArray(stream.vlc_links) ? stream.vlc_links : [];
    const transcoderInfo = state.transcoder || {};
    const transcoderAvailable = transcoderInfo.available === true;
    const transcoderMissing = Array.isArray(transcoderInfo.missing_elements) ? transcoderInfo.missing_elements.join(', ') : '';
    const camOptions = camClientOptions(stream.conditional_access_client || '');
    const caMode = streamCaModeFor(stream);
    const vdrCiPlus = parseVdrCiPlusUri(stream.input_uri || '');
    const dvbTuner = parseDvbTunerUri(stream.input_uri || '');
    const statusYesNo = (value, lang) => value ? (lang === 'en' ? 'yes' : 'да') : (lang === 'en' ? 'no' : 'нет');
    const transcoderStatusFor = (lang) => {
      const no = lang === 'en' ? 'none' : 'нет';
      if (!transcoderAvailable) return `${lang === 'en' ? 'Unavailable' : 'Недоступно'}: ${transcoderMissing || transcoderInfo.message || 'native transcoder components are not available'}`;
      return `${lang === 'en' ? 'Available' : 'Доступно'}: H.264=${transcoderInfo.video_encoder || no}, HEVC=${transcoderInfo.hevc_video_encoder || no}, NVENC ${statusYesNo(transcoderInfo.nvenc_available, lang)}, Intel ${transcoderInfo.intel_available ? (transcoderInfo.intel_encoder || statusYesNo(true, lang)) : no}, x264 ${statusYesNo(transcoderInfo.x264_available, lang)}, x265 ${statusYesNo(transcoderInfo.x265_available, lang)}, AAC ${transcoderInfo.aac_encoder || no}, MP3 ${transcoderInfo.mp3_encoder || no}, MP2 ${transcoderInfo.mp2_encoder_available ? 'TwoLAME' : no}, deinterlace ${statusYesNo(transcoderInfo.deinterlace, lang)}`;
    };
    const transcoderStatusRu = transcoderStatusFor('ru');
    const transcoderStatusEn = transcoderStatusFor('en');
    openModal(`
      <h2 class="stream-edit-heading">${stream.name ? uiBiText('Редактирование канала','Edit channel') : uiBiText('Новый канал','New channel')}<span id="streamEditChannelName">${escapeHtmlValue(stream.name||stream.service_name||stream.id)}</span></h2>
      <div id="streamMediaCodecStatus" class="stream-media-codec-status">
        <div><strong>${subtitleUiTriText('Вход','Input','Ulaz')}:</strong> <span id="streamInputCodecs">${subtitleUiTriText('Ожидание определения кодеков по PMT','Waiting for PMT codecs','Čekanje PMT kodeka')}</span></div>
        <div><strong>${subtitleUiTriText('Выход','Output','Izlaz')}:</strong> <span id="streamOutputCodecs">${subtitleUiTriText('Ожидание определения кодеков по PMT','Waiting for PMT codecs','Čekanje PMT kodeka')}</span></div>
        <button type="button" class="button-secondary" onclick="refreshStreamMediaTracksFromForm()">⟳ ${subtitleUiTriText('Обновить','Refresh','Osvježi')}</button>
      </div>
      <div class="form-grid">
        <div class="form-row full"><label>Имя плитки</label><input class="compact" id="streamName" value="${escapeHtmlValue(stream.name||'')}" data-default-name="${uiEscapeAttr(stream.id)}" placeholder="Belarus 5" oninput="document.getElementById('streamEditChannelName').textContent=this.value||this.dataset.defaultName" /></div>
        <div class="form-row full"><label>${uiBiText('Авторизация зрителей (HTTP/HLS/SRT)','Viewer authorization (HTTP/HLS/SRT)')}</label>
        <small class="field-help">${uiBiText('Наследовать глобальный режим, включить только для этого канала или отключить. IP-фильтр при работающем middleware не применяется.','Inherit global mode, enable for this channel only, or disable. IP filtering is bypassed when middleware is active.')}</small>
        <select id="streamAuthMode">
          <option value="inherit" ${!stream.stream_auth_mode||stream.stream_auth_mode==='inherit'?'selected':''}>${uiBiText('Наследовать глобально','Inherit global')}</option>
          <option value="on" ${stream.stream_auth_mode==='on'?'selected':''}>${uiBiText('Включить middleware','Enable middleware')}</option>
          <option value="off" ${stream.stream_auth_mode==='off'?'selected':''}>${uiBiText('Отключить middleware (IP-фильтр)','Disable middleware (IP filter)')}</option>
        </select></div>
        <div class="form-row full"><div class="input-main-row"><div class="form-row"><label>Входной URL (Основной)</label><input id="streamInput" value="${stream.input_uri||''}" placeholder="rtsp://camera/live, udp://@:9087, udp://239.1.1.1:1234, vdr://host:3000/channel или https://host/live.m3u8" ${caMode==='ciplus'?'readonly':''} oninput="updateDvbTunerVisibility();updateIpSourcePcrVisibility()" /></div><div class="form-row"><label>Интерфейс входа</label><select id="streamInputInterface"><option value="">Auto / все интерфейсы</option>${inputOptions}</select></div><div class="form-row"><label>Режим входа</label><select id="streamInputMode" onchange="updateInputModeVisibility();if(this.value==='vdr'){const ca=document.getElementById('streamCaMode');if(ca){ca.value='ciplus';updateStreamCaMode();}}"><option value="auto" ${(!stream.input_mode || stream.input_mode==='auto')?'selected':''}>Auto</option><option value="rtsp-tcp" ${stream.input_mode==='rtsp-tcp'?'selected':''}>RTSP TCP</option><option value="rtsp-udp" ${stream.input_mode==='rtsp-udp'?'selected':''}>RTSP UDP</option><option value="rtsp-auto" ${stream.input_mode==='rtsp-auto'?'selected':''}>RTSP Auto</option><option value="hls" ${stream.input_mode==='hls'?'selected':''}>HLS</option><option value="http-ts" ${stream.input_mode==='http-ts'?'selected':''}>HTTP MPEG-TS</option><option value="vdr" ${(stream.input_mode==='vdr'||caMode==='ciplus')?'selected':''}>VDR / DVB-CI+</option><option value="caller" ${stream.input_mode==='caller'?'selected':''}>SRT Caller</option><option value="listener" ${stream.input_mode==='listener'?'selected':''}>SRT Listener</option></select></div></div></div>
        <details class="form-row full edit-section edit-collapsible" id="streamDvbTunerPanel" style="display:${String(stream.input_uri||'').toLowerCase().startsWith('dvb://')?'':'none'}">
          <summary class="edit-section-head"><span ${uiBiAttrs('DVB-S/S2 / DVB-T/T2','DVB-S/S2 / DVB-T/T2')}>${uiBiText('DVB-S/S2 / DVB-T/T2','DVB-S/S2 / DVB-T/T2')}</span><small ${uiBiAttrs('Нажмите для настройки','Click to configure')}>${uiBiText('Нажмите для настройки','Click to configure')}</small></summary>
          <div class="edit-collapse-body">
          <div class="stream-video-grid">
            <div class="edit-field"><div class="edit-field-title" ${subtitleUiTriAttrs('Название источника','Source name','Naziv izvora')}>
              ${subtitleUiTriText('Название источника','Source name','Naziv izvora')}</div>
              <small class="field-help" ${subtitleUiTriAttrs('Название для заголовка карты; не влияет на настройку тюнера.','Label for card header; does not change tuning.','Naziv u zaglavlju kartice; ne mijenja ugađanje.')}>
              ${subtitleUiTriText('Название для заголовка карты; не влияет на настройку тюнера.','Label for card header; does not change tuning.','Naziv u zaglavlju kartice; ne mijenja ugađanje.')}</small>
              <input id="streamDvbSatelliteName" maxlength="80" value="${escapeHtmlValue(dvbTuner.satellite_name)}" placeholder="Astra 19.2°E" /></div>
            <div class="edit-field"><div class="edit-field-title">Adapter</div><small class="field-help" ${uiBiAttrs('Номер DVB адаптера в /dev/dvb.','DVB adapter number in /dev/dvb.')}>${uiBiText('Номер DVB адаптера в /dev/dvb.','DVB adapter number in /dev/dvb.')}</small><input id="streamDvbAdapter" type="number" min="0" max="31" value="${dvbTuner.adapter}" /></div>
            <div class="edit-field"><div class="edit-field-title">Frontend</div><small class="field-help" ${uiBiAttrs('Номер frontend внутри выбранного адаптера.','Frontend number inside the selected adapter.')}>${uiBiText('Номер frontend внутри выбранного адаптера.','Frontend number inside the selected adapter.')}</small><input id="streamDvbFrontend" type="number" min="0" max="31" value="${dvbTuner.frontend}" /></div>
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('Частота, MHz','Frequency, MHz')}>${uiBiText('Частота, MHz','Frequency, MHz')}</div><small class="field-help" ${uiBiAttrs('Спутниковая частота транспондера.','Satellite transponder frequency.')}>${uiBiText('Спутниковая частота транспондера.','Satellite transponder frequency.')}</small><input id="streamDvbFrequency" type="number" step="0.001" value="${dvbTuner.frequency_mhz}" /></div>
            <div class="edit-field stream-dvb-terrestrial-only" style="display:none"><div class="edit-field-title" ${subtitleUiTriAttrs('Полоса канала','Channel bandwidth','Širina kanala')}>${subtitleUiTriText('Полоса канала','Channel bandwidth','Širina kanala')}</div><small class="field-help">DVB-T/T2 · 1.712 / 5 / 6 / 7 / 8 / 10 MHz</small><select id="streamDvbBandwidth">${[1712000,5000000,6000000,7000000,8000000,10000000].map(n=>'<option value="'+n+'" '+(Number(dvbTuner.bandwidth_hz)===n?'selected':'')+'>'+(n/1000000)+' MHz</option>').join('')}</select></div>
            <div class="edit-field stream-dvb-satellite-only"><div class="edit-field-title">Symbol Rate</div><small class="field-help" ${uiBiAttrs('Символьная скорость, ksym/s.','Symbol rate in ksym/s.')}>${uiBiText('Символьная скорость, ksym/s.','Symbol rate in ksym/s.')}</small><input id="streamDvbSymbolRate" type="number" value="${dvbTuner.symbol_rate}" /></div>
          </div>
          <div class="stream-video-grid secondary">
            <div class="edit-field stream-dvb-satellite-only"><div class="edit-field-title" ${uiBiAttrs('Поляризация','Polarization')}>${uiBiText('Поляризация','Polarization')}</div><small class="field-help" ${uiBiAttrs('Горизонтальная или вертикальная.','Horizontal or vertical.')}>${uiBiText('Горизонтальная или вертикальная.','Horizontal or vertical.')}</small><select id="streamDvbPolarity"><option value="H" ${dvbTuner.polarity==='H'?'selected':''}>H</option><option value="V" ${dvbTuner.polarity==='V'?'selected':''}>V</option></select></div>
            <div class="edit-field"><div class="edit-field-title">Delivery</div><small class="field-help" ${uiBiAttrs('Стандарт DVB-S или DVB-S2.','DVB-S or DVB-S2 delivery system.')}>${uiBiText('Стандарт DVB-S или DVB-S2.','DVB-S or DVB-S2 delivery system.')}</small><select id="streamDvbDelivery" onchange="updateDvbInputSystemUi()"><option value="dvb-s2" ${dvbTuner.delivery_system==='dvb-s2'?'selected':''}>DVB-S2</option><option value="dvb-s" ${dvbTuner.delivery_system==='dvb-s'?'selected':''}>DVB-S</option><option value="dvb-t2" ${dvbTuner.delivery_system==='dvb-t2'?'selected':''}>DVB-T2</option><option value="dvb-t" ${dvbTuner.delivery_system==='dvb-t'?'selected':''}>DVB-T</option></select></div>
            <div class="edit-field"><div class="edit-field-title">Modulation</div><small class="field-help" ${uiBiAttrs('Тип модуляции; Auto если неизвестно.','Modulation type; use Auto when unknown.')}>${uiBiText('Тип модуляции; Auto если неизвестно.','Modulation type; use Auto when unknown.')}</small><select id="streamDvbModulation"><option value="auto" ${dvbTuner.modulation==='auto'?'selected':''}>Auto</option><option value="qpsk" ${dvbTuner.modulation==='qpsk'?'selected':''}>QPSK</option><option value="8psk" ${dvbTuner.modulation==='8psk'?'selected':''}>8PSK</option><option value="16apsk" ${dvbTuner.modulation==='16apsk'?'selected':''}>16APSK</option><option value="32apsk" ${dvbTuner.modulation==='32apsk'?'selected':''}>32APSK</option><option value="qam16" ${dvbTuner.modulation==='qam16'?'selected':''}>16QAM</option><option value="qam64" ${dvbTuner.modulation==='qam64'?'selected':''}>64QAM</option><option value="qam256" ${dvbTuner.modulation==='qam256'?'selected':''}>256QAM</option></select></div>
            <div class="edit-field stream-dvb-satellite-only"><div class="edit-field-title">FEC</div><small class="field-help" ${uiBiAttrs('Например Auto, 3/4, 5/6.','For example Auto, 3/4, 5/6.')}>${uiBiText('Например Auto, 3/4, 5/6.','For example Auto, 3/4, 5/6.')}</small><input id="streamDvbFec" value="${dvbTuner.fec}" /></div>
            <div class="edit-field stream-dvb-satellite-only"><div class="edit-field-title">DiSEqC</div><small class="field-help" ${uiBiAttrs('-1 отключено; 0..7 — номер источника.','-1 disables it; 0..7 selects the source.')}>${uiBiText('-1 отключено; 0..7 — номер источника.','-1 disables it; 0..7 selects the source.')}</small><input id="streamDvbDiseqc" type="number" min="-1" max="7" value="${dvbTuner.diseqc_source}" /></div>
            <div class="edit-field"><div class="edit-field-title" id="streamDvbStreamIdLabel">ISI / Stream ID</div><small class="field-help" ${uiBiAttrs('-1 для обычного транспондера.','-1 for a normal transponder.')}>${uiBiText('-1 для обычного транспондера.','-1 for a normal transponder.')}</small><input id="streamDvbStreamId" type="number" min="-1" max="255" value="${dvbTuner.stream_id}" /></div>
          </div>
          <div class="stream-video-grid" style="margin-top:8px">
            <div class="edit-field stream-dvb-satellite-only"><div class="edit-field-title">LOF1, kHz</div><small class="field-help" ${uiBiAttrs('Нижняя частота гетеродина LNB.','Low-band LNB oscillator frequency.')}>${uiBiText('Нижняя частота гетеродина LNB.','Low-band LNB oscillator frequency.')}</small><input id="streamDvbLof1" type="number" value="${dvbTuner.lnb_lof1_khz}" /></div>
            <div class="edit-field stream-dvb-satellite-only"><div class="edit-field-title">LOF2, kHz</div><small class="field-help" ${uiBiAttrs('Верхняя частота гетеродина LNB.','High-band LNB oscillator frequency.')}>${uiBiText('Верхняя частота гетеродина LNB.','High-band LNB oscillator frequency.')}</small><input id="streamDvbLof2" type="number" value="${dvbTuner.lnb_lof2_khz}" /></div>
            <div class="edit-field stream-dvb-satellite-only"><div class="edit-field-title">SLOF, kHz</div><small class="field-help" ${uiBiAttrs('Порог переключения low/high band.','Low/high band switching threshold.')}>${uiBiText('Порог переключения low/high band.','Low/high band switching threshold.')}</small><input id="streamDvbSlof" type="number" value="${dvbTuner.lnb_slof_khz}" /></div>
            <div class="edit-field stream-dvb-satellite-only"><div class="edit-field-title">Unicable</div><small class="field-help" ${uiBiAttrs('Off, EN50494 или EN50607/JESS.','Off, EN50494 or EN50607/JESS.')}>${uiBiText('Off, EN50494 или EN50607/JESS.','Off, EN50494 or EN50607/JESS.')}</small><select id="streamDvbUnicableMode" onchange="updateDvbUnicableFields()"><option value="none" ${dvbTuner.unicable_mode==='none'?'selected':''}>Off</option><option value="en50494" ${dvbTuner.unicable_mode==='en50494'?'selected':''}>EN50494</option><option value="en50607" ${dvbTuner.unicable_mode==='en50607'?'selected':''}>EN50607 / JESS</option></select></div>
          </div>
          <div class="stream-video-grid" id="streamDvbUnicableFields" style="margin-top:8px;display:${dvbTuner.unicable_mode==='none'?'none':'grid'}">
            <div class="edit-field"><div class="edit-field-title">User Band</div><small class="field-help" ${uiBiAttrs('Номер SCR/UB выбранного порта.','SCR/UB number for the selected port.')}>${uiBiText('Номер SCR/UB выбранного порта.','SCR/UB number for the selected port.')}</small><input id="streamDvbUb" type="number" min="-1" max="31" value="${dvbTuner.unicable_user_band}" /></div>
            <div class="edit-field"><div class="edit-field-title">UB MHz</div><small class="field-help" ${uiBiAttrs('Центральная частота User Band.','User Band center frequency.')}>${uiBiText('Центральная частота User Band.','User Band center frequency.')}</small><input id="streamDvbUbFrequency" type="number" step="0.001" value="${dvbTuner.unicable_frequency_khz/1000}" /></div>
            <div class="edit-field"><div class="edit-field-title" ${subtitleUiTriAttrs('LNB / спутник','LNB / satellite','LNB / satelit')}>${subtitleUiTriText('LNB / спутник','LNB / satellite','LNB / satelit')}</div><small class="field-help" ${subtitleUiTriAttrs('Выберите вход мультисвитча, LNB 1–4; зависит от настроек устройства.','Select multiswitch input LNB 1–4; mapping depends on hardware.','Odaberite ulaz multiswitcha LNB 1–4; raspored ovisi o uređaju.')}>${subtitleUiTriText('Выберите вход мультисвитча, LNB 1–4; зависит от настроек устройства.','Select multiswitch input LNB 1–4; mapping depends on hardware.','Odaberite ulaz multiswitcha LNB 1–4; raspored ovisi o uređaju.')}</small><select id="streamDvbUnicablePosition">${unicablePositionOptions(dvbTuner.unicable_mode,dvbTuner.unicable_position)}</select></div>
            <div class="edit-field"><div class="edit-field-title">PIN</div><small class="field-help" ${uiBiAttrs('-1 отключает PIN.','-1 disables the PIN.')}>${uiBiText('-1 отключает PIN.','-1 disables the PIN.')}</small><input id="streamDvbUnicablePin" type="number" min="-1" max="255" value="${dvbTuner.unicable_pin}" /></div>
          </div>
          <div class="edit-toggle">
            <div class="edit-field-title" ${subtitleUiTriAttrs('DVB Jitter Buffer','DVB Jitter Buffer','DVB Jitter Buffer')}>${subtitleUiTriText('DVB Jitter Buffer','DVB Jitter Buffer','DVB Jitter Buffer')}</div>
            <small class="field-help" ${subtitleUiTriAttrs('Сглаживание подачи TS: 100 мс на общем транспондере.','Smooth shared transponder TS input by 100 ms.','Izravnava ulaz TS-a za 100 ms po transponderu.')}>${subtitleUiTriText('Сглаживание подачи TS: 100 мс на общем транспондере.','Smooth shared transponder TS input by 100 ms.','Izravnava ulaz TS-a za 100 ms po transponderu.')}</small>
            <label class="checkbox-inline"><input type="checkbox" id="streamDvbJitterEnabled" ${Number(dvbTuner.jitter_ms)>0?'checked':''} /><span ${subtitleUiTriAttrs('Включить','Enable','Uključi')}>${subtitleUiTriText('Включить','Enable','Uključi')}</span></label>
          </div>
          <div class="edit-inline-note" ${uiBiAttrs('PID/SID и параметры dvb:// URL сохраняются.','PID/SID and dvb:// URL parameters are preserved.')}>${uiBiText('PID/SID и неизвестные параметры исходного dvb:// URL сохраняются при редактировании.','PID/SID and unknown parameters from the original dvb:// URL are preserved when editing.')}</div>
          </div>
        </details>
        <div class="form-row full" id="streamSrtInputRow" style="display:${(stream.input_mode==='caller'||stream.input_mode==='listener'||String(stream.input_uri||'').toLowerCase().startsWith('srt://'))?'':'none'}"><label>SRT вход</label><div class="row-inline compact-row"><input id="streamSrtInputLatency" type="number" min="20" max="60000" value="${Number(stream.srt_input_latency_ms||120)}" placeholder="latency ms" /><select id="streamSrtInputPbKeyLen"><option value="16" ${Number(stream.srt_input_pbkeylen||16)===16?'selected':''}>AES-128</option><option value="24" ${Number(stream.srt_input_pbkeylen)===24?'selected':''}>AES-192</option><option value="32" ${Number(stream.srt_input_pbkeylen)===32?'selected':''}>AES-256</option></select><input id="streamSrtInputStreamId" value="${escapeHtmlValue(stream.srt_input_streamid||'')}" placeholder="Stream ID (optional)" /><input id="streamSrtInputPassphrase" type="password" value="${escapeHtmlValue(stream.srt_input_passphrase||'')}" autocomplete="new-password" placeholder="Passphrase 10–79 chars (optional)" /></div><small>Native SRT Caller/Listener. Passphrase пустой = без шифрования. Для шифрования минимум 10 символов.</small></div>
        <div class="form-row full edit-section">
          <div class="edit-toggle">
            <div class="edit-field-title" ${subtitleUiTriAttrs('HTTP TS Jitter Buffer','HTTP TS Jitter Buffer','HTTP TS Jitter Buffer')}>${subtitleUiTriText('HTTP TS Jitter Buffer','HTTP TS Jitter Buffer','HTTP TS Jitter Buffer')}</div>
            <small class="field-help" ${subtitleUiTriAttrs('Сглаживает входной HTTP MPEG-TS, предбуфер 1200 мс.','Smooths incoming HTTP MPEG-TS with a 1200 ms prebuffer.','Izravnava ulazni HTTP MPEG-TS uz međuspremnik 1200 ms.')}>${subtitleUiTriText('Сглаживает входной HTTP MPEG-TS, предбуфер 1200 мс.','Smooths incoming HTTP MPEG-TS with a 1200 ms prebuffer.','Izravnava ulazni HTTP MPEG-TS uz međuspremnik 1200 ms.')}</small>
            <label class="checkbox-inline"><input type="checkbox" id="streamHttpTsJitterEnabled" ${stream.http_ts_input_jitter_enabled===true?'checked':''}/><span ${subtitleUiTriAttrs('Включить','Enable','Uključi')}>${subtitleUiTriText('Включить','Enable','Uključi')}</span></label>
          </div>
        </div>

        <div class="form-row full"><label>HTTP / HLS доступ</label><div class="row-inline compact-row"><select id="streamHlsAccessKeyMode"><option value="none" ${(!stream.hls_access_key_mode||stream.hls_access_key_mode==='none')?'selected':''}>Без ключа</option><option value="header" ${stream.hls_access_key_mode==='header'?'selected':''}>HTTP Header</option><option value="query" ${stream.hls_access_key_mode==='query'?'selected':''}>Query parameter</option></select><input id="streamHlsAccessKeyName" value="${stream.hls_access_key_name||'Authorization'}" placeholder="Authorization или token" /><input id="streamHlsAccessKeyValue" value="${stream.hls_access_key_value||''}" autocomplete="off" placeholder="Bearer TOKEN / значение ключа" /></div><div class="row-inline compact-row" style="margin-top:8px"><input id="streamHlsUserAgent" value="${stream.hls_user_agent||'Mozilla/5.0 DVBStreamer5'}" placeholder="User-Agent" /></div><small>Ключ индивидуален для этого канала. Auto: URL *.m3u8 открывается как HLS, остальные HTTP/HTTPS URL — как single-request MPEG-TS. Для HLS без .m3u8 выбери режим HLS вручную. Для HTTP MPEG-TS ключ применяется к единственному запросу; для HLS — к manifest, variant playlist, сегментам и EXT-X-KEY. Если ключ уже находится в URL, оставь «Без ключа». Для Authorization указывай полное значение, например Bearer xxxxx.</small></div>
        <div class="form-row full edit-section">
          <div class="edit-section-head"><span ${uiBiAttrs('Условный доступ / CAM','Conditional Access / CAM')}>${uiBiText('Условный доступ / CAM','Conditional Access / CAM')}</span><small ${uiBiAttrs('режим задаётся отдельно для канала','configured per channel')}>${uiBiText('режим задаётся отдельно для канала','configured per channel')}</small></div>
          <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('Режим доступа','Access mode')}>${uiBiText('Режим доступа','Access mode')}</div><small class="field-help" ${uiBiAttrs('FTA без CAM; iCAM использует native Newcamd; CI+ получает уже разрешённый TS через VDR.','FTA uses no CAM; iCAM uses native Newcamd; CI+ receives a descrambled TS from VDR.')}>${uiBiText('FTA без CAM; iCAM использует native Newcamd; CI+ получает уже разрешённый TS через VDR.','FTA uses no CAM; iCAM uses native Newcamd; CI+ receives a descrambled TS from VDR.')}</small><select id="streamCaMode" onchange="updateStreamCaMode()"><option value="fta" ${caMode==='fta'?'selected':''} ${uiBiAttrs('FTA / без CAM','FTA / no CAM')}>${uiBiText('FTA / без CAM','FTA / no CAM')}</option><option value="icam" ${caMode==='icam'?'selected':''}>iCAM / Newcamd — native DVB-S/S2</option><option value="hardwareci" ${caMode==='hardwareci'?'selected':''}>Hardware CI / CAM (experimental)</option><option value="ciplus" ${caMode==='ciplus'?'selected':''}>DVB-CI+ / VDR — external CAM</option></select></div>
        </div>
        <div class="form-row full edit-section" id="streamCamRow" style="display:${caMode==='icam'?'':'none'}">
          <div class="edit-section-head">iCAM / Newcamd / TSDecrypt / BISS-1 / BISS-2</div>
          <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('CA-движок','CA engine')}>${uiBiText('CA-движок','CA engine')}</div><small class="field-help" ${uiBiAttrs('Выбор движка только для этой плитки.','Select the CA engine for this tile only.')}>${uiBiText('Выбор движка только для этой плитки.','Select the CA engine for this tile only.')}</small><select id="streamCaEngine" onchange="updateStreamCaEngine()"><option value="newcamd" ${(camClientsForUi().find(client => String(client.id) === String(stream.conditional_access_client || ''))?.backend_id || 'newcamd') === 'newcamd'?'selected':''}>Newcamd / OSCam-mini</option><option value="tsdecrypt" ${camClientsForUi().find(client => String(client.id) === String(stream.conditional_access_client || ''))?.backend_id === 'tsdecrypt'?'selected':''}>TSDecrypt (experimental)</option><option value="biss1" ${camClientsForUi().find(client => String(client.id) === String(stream.conditional_access_client || ''))?.backend_id === 'biss1'?'selected':''} ${subtitleUiTriAttrs('BISS-1 (фиксированный ключ)','BISS-1 (fixed key)','BISS-1 (fiksni ključ)')}>${subtitleUiTriText('BISS-1 (фиксированный ключ)','BISS-1 (fixed key)','BISS-1 (fiksni ključ)')}</option><option value="biss2" ${camClientsForUi().find(client => String(client.id) === String(stream.conditional_access_client || ''))?.backend_id === 'biss2'?'selected':''} ${subtitleUiTriAttrs('BISS-2 (AES-128, режим 1/E)','BISS-2 (AES-128, Mode 1/E)','BISS-2 (AES-128, način 1/E)')}>${subtitleUiTriText('BISS-2 (AES-128, режим 1/E)','BISS-2 (AES-128, Mode 1/E)','BISS-2 (AES-128, način 1/E)')}</option></select></div>
          <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('CAM-клиент','CAM client')}>${uiBiText('CAM-клиент','CAM client')}</div><small class="field-help" ${uiBiAttrs('Выберите клиента для зашифрованного native DVB-S/S2.','Select the client used for encrypted native DVB-S/S2.')}>${uiBiText('Выберите клиента для зашифрованного native DVB-S/S2.','Select the client used for encrypted native DVB-S/S2.')}</small><select id="streamConditionalAccessClient">${camOptions}</select><small class="field-help">CA engine is selected by the CAM client: Newcamd (default), TSDecrypt (experimental), BISS-1 or BISS-2. Configure it under Menu → CAM clients. It affects only this DVB tile.</small></div>
          <div class="edit-field" id="streamEcmPidRow" style="display:none">
            <div class="edit-field-title" data-ui-ru="ECM PID для плитки" data-ui-en="Tile ECM PID" data-ui-hr="ECM PID pločice" data-ui-de="ECM-PID der Kachel">${streamEcmUiText('ECM PID для плитки','Tile ECM PID','ECM PID pločice','ECM-PID der Kachel')}</div>
            <small class="field-help" data-ui-ru="-1 — CAM-клиент; 0 — авто; 1–8190 — фиксированный PID только этого канала." data-ui-en="-1: CAM client; 0: auto; 1–8190: fixed PID for this channel only." data-ui-hr="-1: CAM klijent; 0: automatski; 1–8190: fiksni PID samo za ovaj kanal." data-ui-de="-1: CAM-Client; 0: automatisch; 1–8190: feste PID nur für diesen Kanal.">${streamEcmUiText('-1 — CAM-клиент; 0 — авто; 1–8190 — фиксированный PID только этого канала.','-1: CAM client; 0: auto; 1–8190: fixed PID for this channel only.','-1: CAM klijent; 0: automatski; 1–8190: fiksni PID samo za ovaj kanal.','-1: CAM-Client; 0: automatisch; 1–8190: feste PID nur für diesen Kanal.')}</small>
            <input id="streamCaEcmPid" class="compact" type="number" min="-1" max="8190" step="1" value="${Number.isInteger(stream.ca_ecm_pid) ? stream.ca_ecm_pid : -1}" />
          </div>
        </div>
        <div class="form-row full edit-section" id="streamHardwareCiRow" style="display:${caMode==='hardwareci'?'':'none'}">
          <div class="edit-section-head">Hardware CI / CAM (experimental)</div>
          <label>${graphicsText('Номер CA-устройства на входном DVB-адаптере','CA device index on input DVB adapter','Indeks CA uređaja na ulaznom DVB adapteru','CA-Geräteindex am DVB-Eingangsadapter')}</label>
          <input id="streamHardwareCiDevice" type="number" min="0" max="255" step="1" value="${Number.isInteger(stream.hardware_ci_device)&&stream.hardware_ci_device>=0?stream.hardware_ci_device:0}">
          <label>${graphicsText('Физический CI-слот','Physical CI slot','Fizički CI utor','Physischer CI-Schacht')}</label>
          <input id="streamHardwareCiSlot" type="number" min="0" max="31" step="1" value="${Number.isInteger(stream.hardware_ci_slot)&&stream.hardware_ci_slot>=0?stream.hardware_ci_slot:0}">
          <label>${graphicsText("Назначение CAM","CAM assignment","Dodjela CAM-a","CAM-Zuweisung")}</label>
          <select id="streamHardwareCiAssignment">${["inherit","manual","auto"].map((x,i)=>`<option value="${x}" ${(stream.hardware_ci_assignment||"inherit")===x?"selected":""}>${[graphicsText("Как в службе","Inherit service","Naslijedi","Dienstvorgabe"),graphicsText("Ручное","Manual","Ručno","Manuell"),graphicsText("Автоматическое","Automatic","Automatski","Automatisch")][i]}</option>`).join("")}</select>
          <label>${graphicsText("Приоритет CAM","CAM priority","Prioritet CAM-a","CAM-Priorität")}</label>
          <select id="streamHardwareCiPriority">${[-1,0,1,2].map((x,i)=>`<option value="${x}" ${Number(stream.hardware_ci_priority??-1)===x?"selected":""}>${[graphicsText("Как в службе","Inherit service","Naslijedi","Dienstvorgabe"),graphicsText("Низкий","Low","Nizak","Niedrig"),graphicsText("Нормальный","Normal","Normalan","Normal"),graphicsText("Высокий","High","Visok","Hoch")][i]}</option>`).join("")}</select>
          <label>${graphicsText("Ожидание CAM (−1 наследовать, 0 отключить, до 120 с)","CAM wait (−1 inherit, 0 off, up to 120 s)","Čekanje CAM-a (−1 naslijedi, 0 isključi, do 120 s)","CAM-Wartezeit (−1 Vorgabe, 0 aus, bis 120 s)")}</label>
          <input id="streamHardwareCiWait" type="number" min="-1" max="120" step="1" value="${Number.isInteger(stream.hardware_ci_wait_seconds)?stream.hardware_ci_wait_seconds:-1}">
          <label>${graphicsText('Лимит программ CAM','CAM service limit','Ograničenje servisa CAM','CAM-Programmlimit')}</label>
          <input id="streamHardwareCiLimit" type="number" min="1" max="16" step="1" value="${Number.isInteger(stream.hardware_ci_limit)&&stream.hardware_ci_limit>=1?stream.hardware_ci_limit:1}">
          <small class="field-help">${graphicsText('Каналы одного слота должны иметь одинаковый лимит. Все слоты CA-устройства — один транспондер. Начните с 1, увеличивайте только при поддержке CAM. CI+ через VDR отдельно.','Same slot requires same limit. All slots on one CA device require same transponder. Start at 1; increase only if CAM supports it. CI+ via VDR is separate.','Isti utor zahtijeva isti limit; svi utori CA uređaja isti transponder. Počnite s 1. CI+ preko VDR odvojeno.','Je Schacht gleiches Limit, je CA-Gerät gleicher Transponder. Mit 1 beginnen. CI+ über VDR separat.')}</small>
        </div>
        <div class="form-row full edit-section" id="streamCiPlusRow" style="display:${caMode==='ciplus'?'':'none'}">
          <div class="edit-section-head"><span>DVB-CI+ / VDR</span><small>VDR streamdev</small></div>
          <div class="stream-video-grid">
            <div class="edit-field"><div class="edit-field-title">VDR host</div><small class="field-help" ${uiBiAttrs('Адрес VDR/streamdev сервера.','Address of the VDR/streamdev server.')}>${uiBiText('Адрес VDR/streamdev сервера.','Address of the VDR/streamdev server.')}</small><input id="streamVdrHost" value="${escapeHtmlValue(vdrCiPlus.host)}" placeholder="127.0.0.1" oninput="updateVdrCiPlusPreview()" /></div>
            <div class="edit-field"><div class="edit-field-title">VDR port</div><small class="field-help" ${uiBiAttrs('HTTP порт streamdev; обычно 3000.','streamdev HTTP port; normally 3000.')}>${uiBiText('HTTP порт streamdev; обычно 3000.','streamdev HTTP port; normally 3000.')}</small><input id="streamVdrPort" type="number" min="1" max="65535" value="${Number(vdrCiPlus.port||3000)}" oninput="updateVdrCiPlusPreview()" /></div>
            <div class="edit-field"><div class="edit-field-title">VDR channel</div><small class="field-help" ${uiBiAttrs('Номер канала или VDR channel ID.','Channel number or VDR channel ID.')}>${uiBiText('Номер канала или VDR channel ID.','Channel number or VDR channel ID.')}</small><input id="streamVdrChannel" value="${escapeHtmlValue(vdrCiPlus.channel)}" ${uiBiPlaceholderAttrs('Номер / ID канала','Channel number / ID')} oninput="updateVdrCiPlusPreview()" /></div>
          </div>
          <small id="streamVdrCiPlusPreview" class="edit-inline-note"></small>
          <div class="edit-inline-note" ${uiBiAttrs('VDR управляет tuner/CAM; DVBStreamer5 получает streamdev TS.','VDR owns tuner/CAM; DVBStreamer5 receives streamdev TS.')}>${uiBiText('VDR владеет DVB frontend и CI/CI+ CAM; pairing/authentication остаются в поддерживаемом VDR/vendor CAM stack.','VDR owns the DVB frontend and CI/CI+ CAM; pairing/authentication remain in the supported VDR/vendor CAM stack.')}</div>
        </div>
        <details class="form-row full edit-section edit-collapsible" id="streamEpgOptions">
          <summary class="edit-section-head"><span>EPG / DVB EIT / XMLTV</span><small ${uiBiAttrs('Нажмите для настройки','Click to configure')}>${uiBiText('Нажмите для настройки','Click to configure')}</small></summary>
          <div class="edit-collapse-body">
          <div class="stream-video-grid">
            <div class="edit-toggle"><div class="edit-field-title" ${uiBiAttrs('EPG канала','Channel EPG')}>${uiBiText('EPG канала','Channel EPG')}</div><small class="field-help" ${uiBiAttrs('Собирать Now/Next и расписание из DVB EIT.','Collect Now/Next and schedule from DVB EIT.')}>${uiBiText('Собирать Now/Next и расписание из DVB EIT.','Collect Now/Next and schedule from DVB EIT.')}</small><label class="checkbox-inline"><input id="streamEpgEnabled" type="checkbox" ${stream.epg_enabled===true?'checked':''}/><span ${uiBiAttrs('Включить','Enable')}>${uiBiText('Включить','Enable')}</span></label></div>
            <div class="edit-toggle"><div class="edit-field-title" ${uiBiAttrs('Выход DVB EIT (WISI)','Output DVB EIT (WISI)')}>${uiBiText('Выход DVB EIT (WISI)','Output DVB EIT (WISI)')}</div><small class="field-help" ${uiBiAttrs('Добавлять PID 0x12 на MPEG-TS выходы.','Add DVB EIT PID 0x12 to MPEG-TS outputs.')}>${uiBiText('Добавлять PID 0x12 на MPEG-TS выходы.','Add DVB EIT PID 0x12 to MPEG-TS outputs.')}</small><label class="checkbox-inline"><input id="streamEpgEitOutput" type="checkbox" ${stream.epg_eit_output===true?'checked':''}/><span ${uiBiAttrs('Включить','Enable')}>${uiBiText('Включить','Enable')}</span></label></div>
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('Дней EPG','EPG days')}>${uiBiText('Дней EPG','EPG days')}</div><small class="field-help" ${uiBiAttrs('Хранить расписание на 1–7 дней.','Keep 1–7 days of schedule.')}>${uiBiText('Хранить расписание на 1–7 дней.','Keep 1–7 days of schedule.')}</small><input id="streamEpgDays" type="number" min="1" max="7" value="${Math.max(1,Math.min(7,Number(stream.epg_days||3)))}" /></div>
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('Приоритет EPG','EPG priority')}>${uiBiText('Приоритет EPG','EPG priority')}</div><small class="field-help" ${uiBiAttrs('Авто: сначала EIT, затем внешний XMLTV.','Use XMLTV when satellite EPG is unavailable.')}> ${uiBiText('Авто: сначала EIT, затем внешний XMLTV.','Use XMLTV when satellite EPG is unavailable.')}</small>
              <select id="streamEpgMode">
                <option value="auto" ${(stream.epg_mode||'auto')==='auto'?'selected':''} ${uiBiAttrs('Авто (сначала DVB)','Automatic (DVB first)')}>${uiBiText('Авто (сначала DVB)','Automatic (DVB first)')}</option>
                <option value="dvb" ${stream.epg_mode==='dvb'?'selected':''} ${uiBiAttrs('Только DVB EIT','DVB EIT only')}>${uiBiText('Только DVB EIT','DVB EIT only')}</option>
                <option value="xmltv" ${stream.epg_mode==='xmltv'?'selected':''} ${uiBiAttrs('Только внешний XMLTV','External XMLTV only')}>${uiBiText('Только внешний XMLTV','External XMLTV only')}</option>
              </select>
            </div>
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('Источник XMLTV','XMLTV source')}>${uiBiText('Источник XMLTV','XMLTV source')}</div><small class="field-help" ${uiBiAttrs('Источник загружается по заданному расписанию.','Source follows its configured update schedule.')}>${uiBiText('Источник загружается по заданному расписанию.','Source follows its configured update schedule.')}</small>
              <select id="streamXmltvSourceId" onchange="refreshXmltvChannelOptions()">
                <option value="" ${!stream.xmltv_source_id?'selected':''}>${uiBiText('Любой источник','Any source')}</option>
                ${(state.xmltv_sources||[]).map(src=>`<option value="${escapeHtmlValue(src.id)}" ${src.id===stream.xmltv_source_id?'selected':''}>${escapeHtmlValue(src.name||src.id)}</option>`).join('')}
              </select>
            </div>
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('IPTV tvg-id (Astra)','IPTV tvg-id (Astra)')}>${uiBiText('IPTV tvg-id (Astra)','IPTV tvg-id (Astra)')}</div><small class="field-help" ${uiBiAttrs('ID канала в M3U/XMLTV; не изменяет внутренний ID плитки или настройки EPG.','Channel ID in M3U/XMLTV; does not change the internal tile ID or EPG mapping.')}>${uiBiText('ID канала в M3U/XMLTV; не изменяет внутренний ID плитки или настройки EPG.','Channel ID in M3U/XMLTV; does not change the internal tile ID or EPG mapping.')}</small>
              <input id="streamTvgId" maxlength="128" value="${escapeHtmlValue(stream.tvg_id||'')}" placeholder="a005" />
            </div>
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('ID канала XMLTV','XMLTV channel ID')}>${uiBiText('ID канала XMLTV','XMLTV channel ID')}</div><small class="field-help" ${uiBiAttrs('Введите tvg-id канала или выберите из загруженного XMLTV.','Enter channel tvg-id or select from downloaded XMLTV.')}>${uiBiText('Введите tvg-id канала или выберите из загруженного XMLTV.','Enter channel tvg-id or select from downloaded XMLTV.')}</small>
              <input id="streamXmltvChannelId" list="streamXmltvChannels" value="${escapeHtmlValue(stream.xmltv_channel_id||'')}" placeholder="channel-id" />
              <datalist id="streamXmltvChannels"></datalist>
            </div>
            <div class="edit-field">
              <div class="edit-field-title" ${uiBiAttrs('Выбрать EPG по названию','Select EPG by channel name')}>${uiBiText('Выбрать EPG по названию','Select EPG by channel name')}</div>
              <small class="field-help" ${uiBiAttrs('Поиск по названию или ID; выбор назначит XMLTV каналу.','Search by name or ID; selection assigns the XMLTV channel.')}>${uiBiText('Поиск по названию или ID; выбор назначит XMLTV каналу.','Search by name or ID; selection assigns the XMLTV channel.')}</small>
              <input id="streamXmltvNameSearch" type="search" oninput="refreshXmltvChannelOptions()" ${uiBiPlaceholderAttrs('Название канала…','Channel name…')} />
              <select id="streamXmltvNameMatches" size="5" onchange="selectXmltvChannelByName()" style="width:100%;max-height:145px"></select>
              <button class="button-secondary" type="button" onclick="loadXmltvCatalog()">${uiBiText('Обновить список XMLTV','Refresh XMLTV channel list')}</button>
            </div>
          </div>
          </div>
        </details>
        <div class="form-row full"><label>Резерв / файл замены</label><div class="backup-source"><select id="streamBackupInputType" onchange="updateBackupInputMode()"><option value="url" ${(!stream.backup_input_type || stream.backup_input_type==='url')?'selected':''}>URL резерва</option><option value="file" ${stream.backup_input_type==='file'?'selected':''}>Файл замены</option></select><input id="streamBackupInput" value="${stream.backup_input_uri||''}" placeholder="http://192.168.1.2/..." /><div class="backup-library" id="streamBackupLibrary"><button class="backup-library-button" id="streamBackupLibraryButton" type="button" onclick="toggleBackupFileLibrary()">Выбрать ранее загруженный файл</button><div class="backup-library-menu" id="streamBackupLibraryMenu"></div></div><div class="backup-file-row" id="streamBackupFileRow"><input id="streamBackupFilePicker" type="file" accept="video/*,.ts,.mts,.m2ts,.mp4,.mov,.m4v" onchange="uploadBackupReplacementFile('${stream.id}', this)" /><span id="streamBackupUploadStatus"></span></div></div></div>
        <div class="form-row full" id="streamBackupFileLoopRow"><label>Зациклить файл замены</label><div class="checkbox-inline"><input id="streamBackupFileLoop" type="checkbox" ${stream.backup_file_loop ? 'checked' : ''} /><span>Повторять до появления основного потока</span></div></div>
        <div class="form-row full"><label>Тестовая таблица</label><div class="checkbox-inline"><input id="streamTestPattern" type="checkbox" ${stream.test_pattern ? 'checked' : ''} onchange="updateIpSourcePcrVisibility()" /><span>Использовать вместо входных потоков</span></div></div>
        <div class="form-row full"><label>Интерфейс вывода</label><select class="compact" id="streamInterface" onchange="syncOutputHostWithInterface()"><option value="">Auto / все интерфейсы</option>${outputOptions}</select></div>
        <div class="form-row full"><label>Выходные форматы</label><div id="streamOutputs" class="output-list">${renderOutputRows(outputs, links)}</div><button class="button-secondary" type="button" onclick="addStreamOutput()">+ Добавить формат</button></div>
        <div class="form-row full edit-section">
          <div class="edit-field-title">${subtitleUiTriText('Входная аудиодорожка','Input audio track','Ulazni audio zapis')}</div>
          <small class="field-help">${subtitleUiTriText('Выберите язык, кодек и PID из входной PMT. Авто оставляет все оригинальные дорожки без транскодирования.','Choose language, codec and PID from input PMT. Auto preserves all original tracks without transcoding.','Odaberite jezik, kodek i PID iz PMT-a.')}</small>
          <div class="row-inline compact-row">
            <select id="streamInputAudioPid" data-stream-id="${uiEscapeAttr(stream.id)}" data-saved-pid="${Number(stream.input_audio_pid||0)}" onchange="this.dataset.userSelected='1'">
              <option value="0" ${!stream.input_audio_pid?'selected':''}>${subtitleUiTriText('Авто — исходные дорожки','Auto — original audio tracks','Automatski — izvorni audio zapisi')}</option>
              ${stream.input_audio_pid?'<option value="'+Number(stream.input_audio_pid)+'" selected>'+subtitleUiTriText('Сохранённый PID ','Saved PID ','Spremljeni PID ')+Number(stream.input_audio_pid)+'</option>':''}
            </select>
            <button type="button" class="button-secondary" onclick="refreshStreamMediaTracksFromForm()">⟳ ${subtitleUiTriText('Обновить дорожки','Refresh tracks','Osvježi zapise')}</button>
          </div>
          <small id="streamInputAudioStatus" class="field-help" aria-live="polite"></small>
        </div>
        <div class="form-row full"><label>${subtitleUiTriText('Выходные V-PID / A-PID','Output V-PID / A-PID','Izlazni V-PID / A-PID')}</label><div class="row-inline compact-row"><input class="compact" id="streamVideoPid" type="number" min="16" max="8190" value="${stream.video_pid||258}" placeholder="V-PID 258" /><input class="compact" id="streamAudioPid" type="number" min="16" max="8190" value="${stream.audio_pid||257}" placeholder="A-PID 257" /></div></div>
        <div class="form-row"><label>SID входа</label><input class="compact" id="streamInputServiceId" type="number" min="0" max="65535" value="${stream.input_service_id ?? 0}" placeholder="0 = Auto" /><small>0 = автоопределение SID из PAT; значение 1–65535 = выбрать конкретный входной канал.</small></div>
        <div class="form-row"><label>SID выхода</label><input class="compact" id="streamServiceId" type="number" min="1" max="65535" value="${stream.service_id||1}" placeholder="1" /></div>
        <div class="form-row full"><label>Имя Канала и Провайдер</label><div class="row-inline compact-row"><input class="compact" id="streamServiceName" value="${stream.service_name||''}" placeholder="Belarus 5" /><input class="compact" id="streamProvider" value="${stream.service_provider||''}" placeholder="BTRC" /></div></div>
        <div class="form-row full">
          <label>Target bitrate (кбит/с, для CBR)</label>
          <small class="field-help" ${uiBiAttrs('Реальный выходной битрейт MPEG-TS.','Physical MPEG-TS output bitrate.')}>${uiBiText('Реальный выходной битрейт MPEG-TS.','Physical MPEG-TS output bitrate.')}</small>
          <input id="streamBitrate" type="number" min="100" max="100000" step="1" value="${cbrProfile.bitrateKbps}" placeholder="2000" oninput="updateIpSourcePcrVisibility()" />
        </div>
        <div class="form-row full edit-section">
          <div class="edit-field">
            <div class="edit-field-title" ${uiBiAttrs('CBR: стартовый буфер','CBR: startup buffer')}>${uiBiText('CBR: стартовый буфер','CBR: startup buffer')}</div>
            <small class="field-help" ${uiBiAttrs('Настройка начального запаса MPEG-TS. Текущие параметры временной шкалы сохраняются.','Initial MPEG-TS reserve. Existing transport clock settings are preserved.') }>${uiBiText('Настройка начального запаса MPEG-TS. Текущие параметры временной шкалы сохраняются.','Initial MPEG-TS reserve. Existing transport clock settings are preserved.')}</small>
            <select id="streamCbrStartupMs" aria-label="CBR startup buffer">${cbrStartupOptions}</select>
          </div>
          <div class="edit-toggle" id="streamIpSourceClockRow" hidden>
            <label class="checkbox-inline"><input type="checkbox" id="streamIpSourceClock" ${(stream.ip_source_pcr_passthrough===true||cbrProfile.mode==='source')?'checked':''}/><span data-ui-ru="Сохранять исходный PCR (Source PCR)" data-ui-en="Preserve source PCR (Source PCR)" data-ui-hr="Sačuvaj izvorni PCR (Source PCR)" data-ui-de="Quell-PCR beibehalten (Source PCR)">${streamEcmUiText('Сохранять исходный PCR (Source PCR)','Preserve source PCR (Source PCR)','Sačuvaj izvorni PCR (Source PCR)','Quell-PCR beibehalten (Source PCR)')}</span></label>
            <small class="field-help" data-ui-ru="Для SRT/HTTP MPEG-TS → UDP CBR без транскодирования. Сохраняет шкалу PCR/PTS/DTS и заданный битрейт. После сохранения перезапустите только эту плитку." data-ui-en="For SRT/HTTP MPEG-TS to UDP CBR without transcoding. Preserves PCR/PTS/DTS and the configured bitrate. After saving, restart only this tile." data-ui-hr="Za SRT/HTTP MPEG-TS u UDP CBR bez transkodiranja. Čuva PCR/PTS/DTS i zadani bitrate. Nakon spremanja ponovno pokrenite samo ovu pločicu." data-ui-de="Für SRT/HTTP MPEG-TS zu UDP CBR ohne Transkodierung. Erhält PCR/PTS/DTS und die eingestellte Bitrate. Nach dem Speichern nur diese Kachel neu starten.">${streamEcmUiText('Для SRT/HTTP MPEG-TS → UDP CBR без транскодирования. Сохраняет шкалу PCR/PTS/DTS и заданный битрейт. После сохранения перезапустите только эту плитку.','For SRT/HTTP MPEG-TS to UDP CBR without transcoding. Preserves PCR/PTS/DTS and the configured bitrate. After saving, restart only this tile.','Za SRT/HTTP MPEG-TS u UDP CBR bez transkodiranja. Čuva PCR/PTS/DTS i zadani bitrate. Nakon spremanja ponovno pokrenite samo ovu pločicu.','Für SRT/HTTP MPEG-TS zu UDP CBR ohne Transkodierung. Erhält PCR/PTS/DTS und die eingestellte Bitrate. Nach dem Speichern nur diese Kachel neu starten.')}</small>
          </div>
        </div>
        <div class="form-row full edit-section">
          <div class="edit-toggle"><div class="edit-field-title" ${uiBiAttrs('DVB-субтитры','DVB subtitles')}>${uiBiText('DVB-субтитры','DVB subtitles')}</div><small class="field-help" ${subtitleUiTriAttrs('Передавать DVB-субтитры с транскодированием или без; CMAF не поддерживается.','Pass DVB subtitles with or without transcoding; CMAF unsupported.','Prenesi DVB titlove s transkodiranjem ili bez njega; CMAF nije podržan.')}>${subtitleUiTriText('Передавать DVB-субтитры с транскодированием или без; CMAF не поддерживается.','Pass DVB subtitles with or without transcoding; CMAF unsupported.','Prenesi DVB titlove s transkodiranjem ili bez njega; CMAF nije podržan.')}</small><label class="checkbox-inline"><input id="streamDvbSubtitlesEnabled" type="checkbox" ${stream.dvb_subtitles_enabled===true?'checked':''} onchange="updateDvbSubtitleLanguageControls()"/><span ${uiBiAttrs('Включить','Enable')}>${uiBiText('Включить','Enable')}</span></label></div>
        </div>
        <div class="form-row full edit-section">
          <div class="edit-field"><div class="edit-field-title" ${subtitleUiTriAttrs('Язык DVB-субтитров','DVB subtitle language','Jezik DVB titlova')}>${subtitleUiTriText('Язык DVB-субтитров','DVB subtitle language','Jezik DVB titlova')}</div>
          <small class="field-help" ${subtitleUiTriAttrs('Дорожки берутся из PMT текущего DVB-канала; Авто сохраняет все.','Tracks come from the current DVB service PMT; Auto keeps all.','Titlovi se čitaju iz PMT-a trenutnog DVB kanala; automatski čuva sve.')}>${subtitleUiTriText('Дорожки берутся из PMT текущего DVB-канала; Авто сохраняет все.','Tracks come from the current DVB service PMT; Auto keeps all.','Titlovi se čitaju iz PMT-a trenutnog DVB kanala; automatski čuva sve.')}</small>
          <div class="row-inline compact-row"><select id="streamDvbSubtitlesTrack" data-stream-id="${uiEscapeAttr(stream.id)}" data-saved-track="${uiEscapeAttr(stream.dvb_subtitles_track || 'auto')}" data-saved-language="${uiEscapeAttr(stream.dvb_subtitles_language || 'auto')}" onchange="this.dataset.userSelected='1'"><option value="auto" ${!stream.dvb_subtitles_track || stream.dvb_subtitles_track==='auto'?'selected':''}>${subtitleUiTriText('Авто — все передаваемые','Auto — all transmitted','Automatski — svi dostupni')}</option>${stream.dvb_subtitles_track && stream.dvb_subtitles_track !== 'auto' ? '<option value="' + uiEscapeAttr(stream.dvb_subtitles_track) + '" selected>' + subtitleUiTriText('Сохранено: ','Saved: ','Spremljeno: ') + uiEscapeAttr(stream.dvb_subtitles_track) + '</option>' : ''}</select>
          <button type="button" class="button-secondary" onclick="refreshDvbSubtitleTracksFromForm()">${subtitleUiTriText('Обновить из DVB','Refresh from DVB','Osvježi iz DVB-a')}</button></div>
          <small id="streamDvbSubtitleTracksStatus" class="field-help" aria-live="polite"></small></div>
        </div>
        <div class="form-row full"><label>Транскодирование</label><div class="checkbox-inline"><input id="streamTranscodeEnabled" type="checkbox" ${(stream.transcode_enabled && transcoderAvailable) ? 'checked' : ''} ${transcoderAvailable ? '' : 'disabled'} onchange="updateTranscodeControls()" /><span>Обрабатывать видео/аудио: транскодирование или независимый проброс оригинальных потоков</span></div><small style="color:${transcoderAvailable ? '#7ee2a8' : '#ff9f9f'}" ${uiBiAttrs(transcoderStatusRu, transcoderStatusEn)}>${uiBiText(transcoderStatusRu, transcoderStatusEn)}</small></div>
        <div class="form-row full"><label>HLS архив (DVR)</label><div class="row-inline compact-row"><label class="checkbox-inline"><input id="streamHlsArchiveEnabled" type="checkbox" ${stream.hls_archive_enabled?'checked':''} /><span>Записывать архив</span></label><input id="streamHlsArchiveHours" type="number" min="1" max="168" value="${stream.hls_archive_hours||24}" style="max-width:110px" /><span>часов</span><input id="streamHlsArchivePath" value="${stream.hls_archive_path||'/var/lib/dvbstreamer5/archive'}" placeholder="/var/lib/dvbstreamer5/archive" /></div><small>Архив сохраняет HLS TS-сегменты на диск. Совместимые URL: /КАНАЛ/archive-UTC-ДЛИТЕЛЬНОСТЬ.m3u8, /КАНАЛ/rewind-СЕКУНДЫ.m3u8, /КАНАЛ/timeshift_rel-СЕКУНДЫ.m3u8, /КАНАЛ/timeshift_abs-UTC.m3u8.</small></div>
        <div class="form-row full"><label>HLS контейнер / шифрование</label><div class="row-inline compact-row"><select id="streamHlsContainer"><option value="mpegts" ${(stream.hls_container||'mpegts')==='mpegts'?'selected':''}>MPEG-TS</option><option value="cmaf" ${stream.hls_container==='cmaf'?'selected':''}>fMP4 / CMAF + EXT-X-MAP</option></select><select id="streamHlsEncryption"><option value="none" ${(!stream.hls_encryption||stream.hls_encryption==='none')?'selected':''}>Без шифрования</option><option value="aes-128" ${stream.hls_encryption==='aes-128'?'selected':''}>AES-128</option><option value="sample-aes" ${stream.hls_encryption==='sample-aes'?'selected':''}>SAMPLE-AES (TS/CMAF)</option></select><input id="streamHlsEncryptionKeyUri" value="${stream.hls_encryption_key_uri||'key.bin'}" placeholder="key.bin" /><input id="streamHlsEncryptionKeyHex" value="${stream.hls_encryption_key_hex||''}" autocomplete="off" placeholder="32 hex; пусто = сгенерировать" /></div><small ${uiBiAttrs('CMAF: init.mp4/.m4s и EXT-X-MAP; SAMPLE-AES — TS/CMAF; AES-128 — только MPEG-TS.','CMAF: init.mp4/.m4s with EXT-X-MAP; SAMPLE-AES supports TS/CMAF; AES-128 only MPEG-TS.')}>${uiBiText('CMAF: init.mp4/.m4s и EXT-X-MAP; SAMPLE-AES — TS/CMAF; AES-128 — только MPEG-TS.','CMAF: init.mp4/.m4s with EXT-X-MAP; SAMPLE-AES supports TS/CMAF; AES-128 only MPEG-TS.')}</small></div>
        <div class="form-row full">
          <label ${subtitleUiTriAttrs('HLS сегменты','HLS segments','HLS segmenti')}>${subtitleUiTriText('HLS сегменты','HLS segments','HLS segmenti')}</label>
          <div class="row-inline compact-row">
            <div class="edit-field">
              <div class="edit-field-title" ${subtitleUiTriAttrs('segment_duration (сек)','segment_duration (sec)','segment_duration (sek)')}>${subtitleUiTriText('segment_duration (сек)','segment_duration (sec)','segment_duration (sek)')}</div>
              <small class="field-help" ${subtitleUiTriAttrs('0 = Авто: MPEG-TS 4 с, CMAF 2 с; вручную 1–10.','0 = Auto: MPEG-TS 4 s, CMAF 2 s; custom 1–10.','0 = Auto: MPEG-TS 4 s, CMAF 2 s; ručno 1–10.')}>${subtitleUiTriText('0 = Авто: MPEG-TS 4 с, CMAF 2 с; вручную 1–10.','0 = Auto: MPEG-TS 4 s, CMAF 2 s; custom 1–10.','0 = Auto: MPEG-TS 4 s, CMAF 2 s; ručno 1–10.')}</small>
              <input type="number" id="streamHlsSegmentDuration" min="0" max="10" step="1" value="${Number(stream.hls_segment_duration || 0)}" />
            </div>
            <div class="edit-field">
              <div class="edit-field-title" ${subtitleUiTriAttrs('segment_count (шт)','segment_count (items)','segment_count (kom)')}>${subtitleUiTriText('segment_count (шт)','segment_count (items)','segment_count (kom)')}</div>
              <small class="field-help" ${subtitleUiTriAttrs('0 = Авто: MPEG-TS 8, CMAF 6; вручную 3–30.','0 = Auto: MPEG-TS 8, CMAF 6; custom 3–30.','0 = Auto: MPEG-TS 8, CMAF 6; ručno 3–30.')}>${subtitleUiTriText('0 = Авто: MPEG-TS 8, CMAF 6; вручную 3–30.','0 = Auto: MPEG-TS 8, CMAF 6; custom 3–30.','0 = Auto: MPEG-TS 8, CMAF 6; ručno 3–30.')}</small>
              <input type="number" id="streamHlsSegmentCount" min="0" max="30" step="1" value="${Number(stream.hls_segment_count || 0)}" />
            </div>
          </div>
        </div>
        <details class="form-row full edit-section edit-collapsible" id="streamTranscodeControls" style="display:${(stream.transcode_enabled && transcoderAvailable)?'block':'none'}">
          <summary class="edit-section-head"><span ${uiBiAttrs('Настройки транскодирования','Transcoding settings')}>${uiBiText('Настройки транскодирования','Transcoding settings')}</span><small ${uiBiAttrs('Нажмите для настройки','Click to configure')}>${uiBiText('Нажмите для настройки','Click to configure')}</small></summary>
          <div class="edit-collapse-body">
          <div class="row-inline compact-row" style="margin-bottom:8px">
            <button type="button" class="button-secondary" onclick="copyTranscodeSettings()" ${uiBiAttrs('Копировать настройки транскодирования','Copy transcoding settings')}>${uiBiText('Копировать настройки транскодирования','Copy transcoding settings')}</button>
            <button type="button" class="button-secondary" onclick="pasteTranscodeSettings()" ${uiBiAttrs('Вставить настройки транскодирования','Paste transcoding settings')}>${uiBiText('Вставить настройки транскодирования','Paste transcoding settings')}</button>
          </div>
          <small class="field-help" ${uiBiAttrs('Копируются видео/аудио настройки; адреса, SID и PID не затрагиваются.','Copy video/audio settings to another stream; addresses and PIDs are excluded.')}>${uiBiText('Копируются видео/аудио настройки; адреса, SID и PID не затрагиваются.','Copy video/audio settings to another stream; addresses and PIDs are excluded.')}</small>
          <small id="streamTranscodeTransferStatus" class="field-help" aria-live="polite"></small>
          <div class="transcode-section-caption" ${subtitleUiTriAttrs('Основные параметры видео','Essential video settings','Osnovne video postavke')}>${subtitleUiTriText('Основные параметры видео','Essential video settings','Osnovne video postavke')}</div>
          <div class="stream-video-grid transcode-primary-grid">
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('Видео кодек','Video codec')}>${uiBiText('Видео кодек','Video codec')}</div><small class="field-help" ${uiBiAttrs('Выходной кодек или прямой проброс оригинального видео.','Output codec or direct passthrough of the original video.')}>${uiBiText('Выходной кодек или прямой проброс оригинального видео.','Output codec or direct passthrough of the original video.')}</small><select id="streamTranscodeVideoCodec" onchange="updateTranscodeVideoControls()"><option value="h264" ${(stream.transcode_video_codec||'h264')==='h264'?'selected':''}>H.264</option><option value="hevc" ${stream.transcode_video_codec==='hevc'?'selected':''} ${transcoderInfo.hevc_video_encoder?'':'disabled'} ${uiBiAttrs('H.265 / HEVC' + (transcoderInfo.hevc_video_encoder?'':' — недоступно'),'H.265 / HEVC' + (transcoderInfo.hevc_video_encoder?'':' — unavailable'))}>${uiBiText('H.265 / HEVC' + (transcoderInfo.hevc_video_encoder?'':' — недоступно'),'H.265 / HEVC' + (transcoderInfo.hevc_video_encoder?'':' — unavailable'))}</option><option value="copy" ${stream.transcode_video_codec==='copy'?'selected':''} ${uiBiAttrs('Copy / без перекодирования','Copy / no re-encode')}>${uiBiText('Copy / без перекодирования','Copy / no re-encode')}</option></select></div>
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('Кодировщик','Encoder')}>${uiBiText('Кодировщик','Encoder')}</div><small class="field-help" ${uiBiAttrs('Auto выбирает NVENC → QSV/VAAPI → CPU.','Auto selects NVENC → QSV/VAAPI → CPU.')}>${uiBiText('Auto выбирает NVENC → QSV/VAAPI → CPU.','Auto selects NVENC → QSV/VAAPI → CPU.')}</small><select id="streamTranscodeVideoEncoder" onchange="updateTranscodeVideoControls()"><option value="auto" ${(!stream.transcode_video_encoder||stream.transcode_video_encoder==='auto')?'selected':''}>Auto</option><option value="nvenc" ${stream.transcode_video_encoder==='nvenc'?'selected':''} ${transcoderInfo.nvenc_available?'':'disabled'} ${uiBiAttrs('NVIDIA NVENC' + (transcoderInfo.nvenc_available?'':' — недоступен'),'NVIDIA NVENC' + (transcoderInfo.nvenc_available?'':' — unavailable'))}>${uiBiText('NVIDIA NVENC' + (transcoderInfo.nvenc_available?'':' — недоступен'),'NVIDIA NVENC' + (transcoderInfo.nvenc_available?'':' — unavailable'))}</option><option value="qsv" ${stream.transcode_video_encoder==='qsv'?'selected':''} ${transcoderInfo.intel_available?'':'disabled'}>Intel QSV / oneVPL</option><option value="vaapi" ${stream.transcode_video_encoder==='vaapi'?'selected':''} ${transcoderInfo.intel_available?'':'disabled'}>Intel VAAPI direct</option><option value="cpu" ${stream.transcode_video_encoder==='cpu'?'selected':''} ${transcoderInfo.x264_available?'':'disabled'}>CPU / OpenH264 / Kvazaar</option></select></div>
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('Декодер H.264','H.264 decoder')}>${uiBiText('Декодер H.264','H.264 decoder')}</div><small class="field-help" ${uiBiAttrs('Декодирование H.264. Intel HW требует oneVPL 2.1+; для Haswell/i965 пока используйте software decoder с аппаратным VAAPI encoder.','H.264 decoding. Intel HW needs oneVPL 2.1+; Haswell/i965 currently needs software decode with VAAPI hardware encode.')}>${uiBiText('Декодирование H.264. Intel HW требует oneVPL 2.1+; для Haswell/i965 пока используйте software decoder с аппаратным VAAPI encoder.','H.264 decoding. Intel HW needs oneVPL 2.1+; Haswell/i965 currently needs software decode with VAAPI hardware encode.')}</small><select id="streamTranscodeVideoDecoder"><option value="auto" ${(!stream.transcode_video_decoder||(stream.transcode_video_decoder==='auto'||stream.transcode_video_decoder==='openh264'))?'selected':''} ${uiBiAttrs('Авто (по умолчанию)','Auto (default)')}>${uiBiText('Авто (по умолчанию)','Auto (default)')}</option><option value="nvidia_hw" ${stream.transcode_video_decoder==='nvidia_hw'?'selected':''} ${transcoderInfo.nvenc_available?'':'disabled'} ${uiBiAttrs('NVIDIA HW / NVDEC (аппаратное декодирование)','NVIDIA HW / NVDEC (hardware decode)')}>${uiBiText('NVIDIA HW / NVDEC','NVIDIA HW / NVDEC')}</option><option value="intel_hw" ${stream.transcode_video_decoder==='intel_hw'?'selected':''} ${transcoderInfo.intel_hw_decoder_available?'':'disabled'} ${uiBiAttrs('Intel HW / oneVPL (аппаратное декодирование)','Intel HW / oneVPL (hardware decode)')}>${uiBiText('Intel HW / oneVPL','Intel HW / oneVPL')}</option><option value="ittiam" ${stream.transcode_video_decoder==='ittiam'?'selected':''}>Ittiam libavc</option><option value="ffmpeg" ${stream.transcode_video_decoder==='ffmpeg'?'selected':''} ${transcoderInfo.ffmpeg_avc_decoder_available?'':'disabled'} ${uiBiAttrs('FFmpeg libavcodec (H.264, чересстрочный PAL)','FFmpeg libavcodec (H.264, interlaced PAL)')}>FFmpeg libavcodec</option></select></div>
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('Разрешение','Resolution')}>${uiBiText('Разрешение','Resolution')}</div><small class="field-help" ${uiBiAttrs('Размер выходного видео после масштабирования.','Output video size after scaling.')}>${uiBiText('Размер выходного видео после масштабирования.','Output video size after scaling.')}</small><select id="streamTranscodeResolution" onchange="applyRecommendedTranscodeBitrate()"><option value="3840x2160" ${stream.transcode_resolution==='3840x2160'?'selected':''}>3840×2160 / 4K UHD</option><option value="3200x1800" ${stream.transcode_resolution==='3200x1800'?'selected':''}>3200×1800 / 3K</option><option value="2560x1440" ${stream.transcode_resolution==='2560x1440'?'selected':''}>2560×1440 / 2K QHD</option><option value="1920x1080" ${(!stream.transcode_resolution||stream.transcode_resolution==='1920x1080')?'selected':''}>1920×1080 / Full HD</option><option value="1280x720" ${stream.transcode_resolution==='1280x720'?'selected':''}>1280×720 / HD</option><option value="1024x576" ${stream.transcode_resolution==='1024x576'?'selected':''}>1024×576 / SD 16:9</option><option value="720x576_16_9" ${stream.transcode_resolution==='720x576_16_9'?'selected':''}>720×576 / anamorphic 16:9</option><option value="720x576" ${stream.transcode_resolution==='720x576'?'selected':''}>720×576 / PAL SD</option></select></div>
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('Видео bitrate, kbps','Video bitrate, kbps')}>${uiBiText('Видео bitrate, kbps','Video bitrate, kbps')}</div><small class="field-help" ${uiBiAttrs('Целевой CBR видеокодировщика.','Target CBR for the video encoder.')}>${uiBiText('Целевой CBR видеокодировщика.','Target CBR for the video encoder.')}</small><input id="streamTranscodeBitrate" type="number" min="500" max="100000" step="100" value="${Math.round((stream.transcode_video_bitrate||6000000)/1000)}" /></div>
          </div>
          <div class="edit-field" id="streamWisiAutomaticProfileInfo">
            <div class="edit-field-title" ${uiBiAttrs('Профиль MPEG-TS для WISI — автоматически','WISI MPEG-TS profile — automatic')}>${uiBiText('Профиль MPEG-TS для WISI — автоматически','WISI MPEG-TS profile — automatic')}</div>
            <small class="field-help" ${uiBiAttrs('При транскодировании в UDP-CBR автоматически применяется HRD/VBV кодировщика и сглаживание PCR; в UDP-VBR — адаптивное ограничение коротких всплесков без добавления NULL-пакетов. Copy не изменяется.','Transcoded UDP-CBR automatically uses encoder HRD/VBV and PCR smoothing; UDP-VBR uses bounded peak pacing without NULL stuffing. Copy stays unchanged.')}>${uiBiText('При транскодировании в UDP-CBR автоматически применяется HRD/VBV кодировщика и сглаживание PCR; в UDP-VBR — адаптивное ограничение коротких всплесков без добавления NULL-пакетов. Copy не изменяется.','Transcoded UDP-CBR automatically uses encoder HRD/VBV and PCR smoothing; UDP-VBR uses bounded peak pacing without NULL stuffing. Copy stays unchanged.')}</small>
          </div>
          <div class="edit-field" id="streamIntelPresetRow">
            <div class="edit-field-title" ${subtitleUiTriAttrs('Intel preset','Intel preset','Intel preset')}>Intel preset</div>
            <small class="field-help" ${subtitleUiTriAttrs('Авто выбирает Balanced или Quality; вручную можно переопределить.','Auto selects Balanced or Quality; manual override available.','Auto bira Balanced ili Quality; moguće ručno odabrati.') }>${subtitleUiTriText('Авто выбирает Balanced или Quality; вручную можно переопределить.','Auto selects Balanced or Quality; manual override available.','Auto bira Balanced ili Quality; moguće ručno odabrati.')}</small>
            <select id="streamIntelPresetMode">
              <option value="auto" ${(!stream.intel_preset_mode||stream.intel_preset_mode==='auto')?'selected':''}>Auto</option>
              <option value="balanced" ${stream.intel_preset_mode==='balanced'?'selected':''}>Balanced</option>
              <option value="quality" ${stream.intel_preset_mode==='quality'?'selected':''}>Quality</option>
            </select>
          </div>
          <div class="edit-field">
            <div class="edit-field-title" ${uiBiAttrs('Профиль H.264','H.264 profile')}>${uiBiText('Профиль H.264','H.264 profile')}</div>
            <small class="field-help" ${uiBiAttrs('Auto: Main для SD 720×576; для остальных разрешений профиль выбирается автоматически.','Auto: Main for SD 720×576; other resolutions use automatic profile selection.')}>${uiBiText('Auto: Main для SD 720×576; для остальных разрешений профиль выбирается автоматически.','Auto: Main for SD 720×576; other resolutions use automatic profile selection.')}</small>
            <select id="streamTranscodeProfileMode">
              <option value="auto" ${(!stream.transcode_profile_mode||stream.transcode_profile_mode==='auto')?'selected':''}>Auto</option>
              <option value="main" ${stream.transcode_profile_mode==='main'?'selected':''}>Main</option>
              <option value="high" ${stream.transcode_profile_mode==='high'?'selected':''}>High</option>
            </select>
          </div>
          <div class="stream-video-grid transcode-quick-grid">
            <div class="edit-field"><div class="edit-field-title">FPS</div><small class="field-help" ${uiBiAttrs('Частота кадров выходного потока.','Output stream frame rate.')}>${uiBiText('Частота кадров выходного потока.','Output stream frame rate.')}</small><select id="streamTranscodeFps"><option value="25" ${Number(stream.transcode_fps||25)===25?'selected':''}>25</option><option value="50" ${Number(stream.transcode_fps)===50?'selected':''}>50</option><option value="29.97" ${Math.abs(Number(stream.transcode_fps)-29.97)<0.01?'selected':''}>29.97</option><option value="30" ${Number(stream.transcode_fps)===30?'selected':''}>30</option><option value="59.94" ${Math.abs(Number(stream.transcode_fps)-59.94)<0.01?'selected':''}>59.94</option><option value="60" ${Number(stream.transcode_fps)===60?'selected':''}>60</option></select></div>
            <div class="edit-field">
              <div class="edit-field-title" ${uiBiAttrs('Деинтерлейсинг','Deinterlacing')}>${uiBiText('Деинтерлейсинг','Deinterlacing')}</div>
              <small class="field-help" ${uiBiAttrs('50p Bob: два кадра из двух полей; FPS автоматически 50.','50p Bob: one frame per field; FPS automatically 50.') }>${uiBiText('50p Bob: два кадра из двух полей; FPS автоматически 50.','50p Bob: one frame per field; FPS automatically 50.')}</small>
              <select id="streamTranscodeDeinterlaceMode" onchange="if(this.value==='bob50'){const fps=document.getElementById('streamTranscodeFps');if(fps)fps.value='50';}">
                <option value="legacy" ${(!stream.transcode_deinterlace_mode||stream.transcode_deinterlace_mode==='legacy')?'selected':''}>${uiBiText('Как раньше (совместимость)','Legacy (compatibility)')}</option>
                <option value="off" ${stream.transcode_deinterlace_mode==='off'?'selected':''}>${uiBiText('Выключено','Off')}</option>
                <option value="25p" ${stream.transcode_deinterlace_mode==='25p'?'selected':''}>${uiBiText('25p — устранить гребёнку','25p — remove combing')}</option>
                <option value="bob50" ${stream.transcode_deinterlace_mode==='bob50'?'selected':''}>${uiBiText('50p Bob — плавное движение','50p Bob — smooth motion')}</option>
              </select>
              <input id="streamTranscodeDeinterlace" type="checkbox" style="display:none" ${stream.transcode_deinterlace!==false?'checked':''}/>
            </div>
          </div>
          <div class="transcode-section-caption" ${subtitleUiTriAttrs('Аудио и адаптивное качество','Audio and adaptive streaming','Zvuk i prilagodljiva kvaliteta')}>${subtitleUiTriText('Аудио и адаптивное качество','Audio and adaptive streaming','Zvuk i prilagodljiva kvaliteta')}</div>
          <div class="stream-video-grid transcode-audio-grid">
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('Аудио кодек','Audio codec')}>${uiBiText('Аудио кодек','Audio codec')}</div><small class="field-help" ${uiBiAttrs('Copy сохраняет исходную аудиодорожку без перекодирования.','Copy preserves the original audio without re-encoding.')}>${uiBiText('Copy сохраняет исходную аудиодорожку без перекодирования.','Copy preserves the original audio without re-encoding.')}</small><select id="streamTranscodeAudioCodec" onchange="updateTranscodeAudioControls()"><option value="copy" ${stream.transcode_audio_codec==='copy'?'selected':''}>Copy</option><option value="aac" ${(stream.transcode_audio_codec||'aac')==='aac'?'selected':''} ${transcoderInfo.aac_encoder?'':'disabled'}>AAC-LC</option><option value="mp3" ${stream.transcode_audio_codec==='mp3'?'selected':''} ${transcoderInfo.mp3_encoder?'':'disabled'}>MP3</option><option value="mp2" ${stream.transcode_audio_codec==='mp2'?'selected':''} ${transcoderInfo.mp2_encoder_available?'':'disabled'}>MP2 / MPEG-1 Layer II</option></select></div>
            <div class="edit-field"><div class="edit-field-title" ${uiBiAttrs('Аудио bitrate','Audio bitrate')}>${uiBiText('Аудио bitrate','Audio bitrate')}</div><small class="field-help" ${uiBiAttrs('Используется только при перекодировании аудио.','Used only when audio is being re-encoded.')}>${uiBiText('Используется только при перекодировании аудио.','Used only when audio is being re-encoded.')}</small><select id="streamTranscodeAudioBitrate" ${stream.transcode_audio_codec==='copy'?'disabled':''}><option value="96000" ${(stream.transcode_audio_bitrate||192000)===96000?'selected':''}>96 kbps</option><option value="128000" ${(stream.transcode_audio_bitrate||192000)===128000?'selected':''}>128 kbps</option><option value="160000" ${(stream.transcode_audio_bitrate||192000)===160000?'selected':''}>160 kbps</option><option value="192000" ${(stream.transcode_audio_bitrate||192000)===192000?'selected':''}>192 kbps</option><option value="256000" ${(stream.transcode_audio_bitrate||192000)===256000?'selected':''}>256 kbps</option><option value="320000" ${(stream.transcode_audio_bitrate||192000)===320000?'selected':''}>320 kbps</option></select></div>
            <div class="edit-toggle"><div class="edit-field-title">HLS ABR</div><small class="field-help" ${uiBiAttrs('Создаёт master.m3u8 и дополнительные профили качества.','Creates master.m3u8 and additional quality renditions.')}>${uiBiText('Создаёт master.m3u8 и дополнительные профили качества.','Creates master.m3u8 and additional quality renditions.')}</small><label class="checkbox-inline"><input id="streamTranscodeMultibitrate" type="checkbox" ${stream.transcode_multibitrate_enabled?'checked':''} /><span ${uiBiAttrs('Мультибитрейт','Multibitrate')}>${uiBiText('Мультибитрейт','Multibitrate')}</span></label></div>
          </div>
          <small class="field-help" ${subtitleUiTriAttrs('Profile — Авто; расширенные настройки рассчитываются по FPS и битрейту.','Profile — Auto; advanced settings follow FPS and bitrate.','Profil — Automatski; napredne postavke slijede FPS i bitrate.')}> ${subtitleUiTriText('Profile — Авто; параметры рассчитываются по FPS, разрешению и качеству для CPU, NVIDIA и Intel.','Profile — Auto; parameters follow FPS, resolution and quality for CPU, NVIDIA and Intel.','Profil — Automatski; parametri slijede FPS, rezoluciju i kvalitetu za CPU, NVIDIA i Intel.')} </small>
          </div>
        </details>
        <div class="form-row full"><label>Online / OnDemand</label><select id="streamActivationMode" onchange="const a=document.getElementById('streamAutoStart');if(a){a.disabled=this.value==='ondemand';if(this.value==='ondemand')a.checked=false;}"><option value="online" ${(stream.activation_mode||'online')==='online'?'selected':''}>Online</option><option value="ondemand" ${stream.activation_mode==='ondemand'?'selected':''}>OnDemand</option></select><small ${uiBiAttrs('OnDemand: запуск по первому HTTP/HLS клиенту, остановка без клиентов; для UDP/RTP/SRT/RTSP/RTMP — Online.','OnDemand: starts for the first HTTP/HLS client and stops when idle; use Online for UDP/RTP/SRT/RTSP/RTMP.')}>${uiBiText('OnDemand: запуск по первому HTTP/HLS клиенту, остановка без клиентов; для UDP/RTP/SRT/RTSP/RTMP — Online.','OnDemand: starts for the first HTTP/HLS client and stops when idle; use Online for UDP/RTP/SRT/RTSP/RTMP.')}</small></div>
        <div class="form-row full"><label>Автозапуск</label><div class="checkbox-inline"><input id="streamAutoStart" type="checkbox" ${stream.auto_start ? 'checked' : ''} ${stream.activation_mode==='ondemand' ? 'disabled' : ''} /><span>Запускать после перезапуска программы</span></div></div>
        <div class="form-row full" id="streamCbrRow"><label>Включить CBR</label><div class="checkbox-inline"><input id="streamCbr" type="checkbox" ${stream.cbr ? 'checked' : ''} onchange="syncUdpCbrModeFromCheckbox()" /><span>CBR</span></div><small>CBR поддерживается для UDP, HTTP, HLS и SRT.</small></div>
        <div class="form-row full"><label>Включить Remap</label><div class="checkbox-inline"><input id="streamRemapEnabled" type="checkbox" ${stream.remap_enabled ? 'checked' : ''} /><span>Remap PID / Service</span></div><small>Для MPEG-TS: SID входа 0 = автоопределение программы из PAT; ненулевой SID выбирает конкретный входной канал. SID выхода всегда задаётся отдельно и используется для Remap в PAT/PMT/SDT. V-PID и A-PID задают выходные PID.</small></div>
      </div>
      <div class="modal-actions">
        <button class="button-secondary" onclick="closeModal()">Отмена</button>
        <button class="button-primary" onclick="saveStream('${stream.id}')">Сохранить</button>
      </div>
    `);
    document.getElementById('modalContent').classList.add('stream-modal');
    updateHeaderHeight();
    document.getElementById('modal').classList.add('stream-open');
    document.getElementById('streamCbr').checked = outputType === 'udp-cbr' || (outputType !== 'udp-vbr' && stream.cbr);
    updateInputModeVisibility();
    updateDvbTunerVisibility();
    updateDvbUnicableFields();
    updateStreamCaMode();
    updateBackupInputMode();
    updateTranscodeControls();
    updateDvbSubtitleLanguageControls();
    void loadStreamMediaTracks(stream.id);
    void loadDvbSubtitleTracks(stream.id);
    loadUploadedBackupFiles();
    updateOutputHints();
    // Closed by default. Request the possibly large channel-name catalog
    // only after the user expands EPG, not for every tile edit.
    const epgPanel = document.getElementById('streamEpgOptions');
    epgPanel?.addEventListener('toggle', () => {
      if (!epgPanel.open) return;
      if (!xmltvCatalog.length) void loadXmltvCatalog();
      else {
        refreshXmltvChannelOptions();
        populateXmltvSelectedName();
      }
    });
  };

  const formLoaders = [];
  if (!state.interfaces || !state.interfaces.length) formLoaders.push(loadInterfaces());
  if (!camClientsLoaded) formLoaders.push(loadCamClients().then(()=>{ camClientsLoaded = true; }));
  if (formLoaders.length) Promise.all(formLoaders).then(renderStreamForm);
  else renderStreamForm();
}

const transcodeFieldClipboardSchema = 'DVBStreamer5/transcode-settings';
const transcodeClipboardFields = Object.freeze([
  ['streamTranscodeVideoCodec','transcode_video_codec','select'],
  ['streamTranscodeVideoEncoder','transcode_video_encoder','select'],
  ['streamIntelPresetMode','intel_preset_mode','select'],
  ['streamTranscodeProfileMode','transcode_profile_mode','select'],
  ['streamTranscodeVideoDecoder','transcode_video_decoder','select'],
  ['streamTranscodeResolution','transcode_resolution','select'],
  ['streamTranscodeBitrate','transcode_video_bitrate_kbps','number'],
  ['streamTranscodeFps','transcode_fps','select'],
  ['streamTranscodeDeinterlace','transcode_deinterlace','checkbox'],
  ['streamTranscodeDeinterlaceMode','transcode_deinterlace_mode','select'],
  ['streamTranscodeMultibitrate','transcode_multibitrate_enabled','checkbox'],
  ['streamTranscodeAudioCodec','transcode_audio_codec','select'],
  ['streamTranscodeAudioBitrate','transcode_audio_bitrate','select']
]);
let transcodeClipboardFallback = null;
function transcodeSettingsSnapshot() {
  const fields = {};
  for (const [id,key,type] of transcodeClipboardFields) {
    const element = document.getElementById(id);
    if (!element) throw new Error('Transcoding editor field missing: ' + id);
    fields[key] = type === 'checkbox' ? element.checked :
      type === 'number' ? Number(element.value) : element.value;
  }
  return {schema:transcodeFieldClipboardSchema, version:1, settings:fields};
}
async function copyTranscodeSettings() {
  try {
    const text = JSON.stringify(transcodeSettingsSnapshot(), null, 2);
    // Always retain an in-page fallback for HTTP panel URLs where browsers
    // forbid asynchronous clipboard access outside a secure context.
    transcodeClipboardFallback = text;
    let written = false;
    if (navigator.clipboard?.writeText) {
      try { await navigator.clipboard.writeText(text); written = true; }
      catch (_) {}
    }
    if (!written) {
      const hidden = document.createElement('textarea');
      hidden.value = text;
      hidden.setAttribute('readonly','');
      hidden.style.cssText = 'position:fixed;left:-10000px;top:0';
      document.body.appendChild(hidden);
      hidden.select();
      try { written = document.execCommand('copy'); } catch (_) {}
      hidden.remove();
    }
    uiTranscodeTransferNotice(written
      ? uiBiText('Настройки транскодирования скопированы в буфер обмена',
                 'Transcoding settings copied to clipboard')
      : uiBiText('Настройки транскодирования скопированы для другой плитки',
                 'Transcoding settings copied for use in another tile'));
  } catch (error) { uiError(error?.message || error); }
}
function uiTranscodeTransferNotice(message) {
  const output = document.getElementById('streamTranscodeTransferStatus');
  if (output) {
    output.textContent = message;
    output.style.color = '#7ee2a8';
  }
}
async function pasteTranscodeSettings() {
  if (state.transcoder?.available !== true) {
    uiError(uiBiText('На этом сервере транскодирование недоступно',
                     'Transcoding is unavailable on this server'));
    return;
  }
  let raw = '';
  if (navigator.clipboard?.readText) {
    try { raw = await navigator.clipboard.readText(); } catch (_) {}
  }
  let incoming = null;
  for (const source of [raw, transcodeClipboardFallback]) {
    if (!source) continue;
    try {
      const data = JSON.parse(source);
      if (data && data.schema === transcodeFieldClipboardSchema &&
          data.version === 1 && data.settings &&
          typeof data.settings === 'object' && !Array.isArray(data.settings)) {
        incoming = data.settings;
        break;
      }
    } catch (_) {}
  }
  if (!incoming) {
    uiError(uiBiText('Буфер обмена не содержит настроек транскодирования DVBStreamer5',
                     'Clipboard does not contain DVBStreamer5 transcoding settings'));
    return;
  }
  // Validate every field before touching the form, so malformed or
  // foreign clipboard data cannot partially overwrite the destination.
  const pending = [];
  let skipped = 0;
  for (const [id,key,type] of transcodeClipboardFields) {
    if (!Object.prototype.hasOwnProperty.call(incoming,key)) continue;
    const element = document.getElementById(id);
    if (!element) continue;
    const value = incoming[key];
    if (type === 'checkbox') {
      if (typeof value !== 'boolean') { ++skipped; continue; }
      pending.push([element,type,value]);
    } else if (type === 'number') {
      const n = Number(value);
      if (!Number.isFinite(n) || n < 0 ||
          (element.min && n < Number(element.min)) ||
          (element.max && n > Number(element.max))) {
        ++skipped; continue;
      }
      pending.push([element,type,String(n)]);
    } else {
      if (typeof value !== 'string') { ++skipped; continue; }
      const option = Array.from(element.options).find(o => o.value === value);
      if (!option || option.disabled) { ++skipped; continue; }
      pending.push([element,type,value]);
    }
  }
  if (!pending.length) {
    uiError(uiBiText('Нет совместимых параметров для вставки',
                     'No compatible transcoding settings to paste'));
    return;
  }
  // Temporarily open the transcoder panel; no persistence occurs until Save.
  const enabled = document.getElementById('streamTranscodeEnabled');
  if (enabled && !enabled.disabled) enabled.checked = true;
  updateTranscodeControls();
  const panel = document.getElementById('streamTranscodeControls');
  if (panel) panel.open = true;
  for (const [element,type,value] of pending)
    if (type === 'checkbox') element.checked = value;
    else element.value = value;
  updateTranscodeVideoControls();
  updateTranscodeAudioControls();
  const message = uiBiText('Настройки вставлены. Нажмите «Сохранить».',
                           'Transcoding settings pasted. Save to apply.');
  uiTranscodeTransferNotice(message + (skipped ? ' (' + skipped + ' skipped)' : ''));
  if (skipped) uiError(uiBiText(
    'Некоторые настройки недоступны на этом сервере и пропущены',
    'Some settings are unavailable on this server and were not pasted'));
}

function updateTranscodeControls() {
  const enabled = document.getElementById('streamTranscodeEnabled');
  const controls = document.getElementById('streamTranscodeControls');
  const available = state.transcoder?.available === true;
  if (enabled && !available) {
    enabled.checked = false;
    enabled.disabled = true;
  }
  if (controls) controls.style.display = available && enabled && enabled.checked ? 'block' : 'none';
  updateTranscodeVideoControls();
  updateTranscodeAudioControls();
  updateOutputHints();
}
function updateTranscodeVideoControls() {
  const codec = document.getElementById('streamTranscodeVideoCodec');
  const encoder = document.getElementById('streamTranscodeVideoEncoder');
  const resolution = document.getElementById('streamTranscodeResolution');
  const bitrate = document.getElementById('streamTranscodeBitrate');
  const multibitrate = document.getElementById('streamTranscodeMultibitrate');
  const copy = codec && codec.value === 'copy';
  const hevc = codec && codec.value === 'hevc';
  // Keep stored values intact while Copy bypasses the video encoder.
  for (const id of ['streamTranscodeFps','streamTranscodeDeinterlace']) {
    const control = document.getElementById(id);
    if (control) control.disabled = Boolean(copy);
  }
  if (encoder) {
    encoder.disabled = copy;
    const nvenc = encoder.querySelector('option[value="nvenc"]');
    const qsv = encoder.querySelector('option[value="qsv"]');
    const vaapi = encoder.querySelector('option[value="vaapi"]');
    const cpu = encoder.querySelector('option[value="cpu"]');
    if (nvenc) nvenc.disabled = hevc ? state.transcoder?.nvenc_hevc_available !== true : state.transcoder?.nvenc_available !== true;
    if (qsv) qsv.disabled = hevc ? state.transcoder?.intel_hevc_available !== true : state.transcoder?.intel_available !== true;
    if (vaapi) vaapi.disabled = hevc ? state.transcoder?.intel_hevc_available !== true : state.transcoder?.intel_available !== true;
    if (cpu) cpu.disabled = hevc ? state.transcoder?.x265_available !== true : state.transcoder?.x264_available !== true;
    if (!copy && encoder.selectedOptions[0]?.disabled) encoder.value = 'auto';
  }
  if (resolution) resolution.disabled = copy;
  if (bitrate) bitrate.disabled = copy;
  if (multibitrate) multibitrate.disabled = copy;
}
function updateTranscodeAudioControls() {
  const codec = document.getElementById('streamTranscodeAudioCodec');
  const bitrate = document.getElementById('streamTranscodeAudioBitrate');
  if (codec && bitrate) bitrate.disabled = codec.value === 'copy';
}

function applyRecommendedTranscodeBitrate() {
  const resolution = document.getElementById('streamTranscodeResolution');
  const bitrate = document.getElementById('streamTranscodeBitrate');
  if (!resolution || !bitrate) return;
  const defaults = {'3840x2160':25000,'3200x1800':18000,'2560x1440':12000,'1920x1080':6000,'1280x720':3500,'1024x576':2500,'720x576_16_9':2000,'720x576':2000};
  bitrate.value = defaults[resolution.value] || 6000;
}
function syncUdpCbrModeFromCheckbox() {
  const cbrInput = document.getElementById('streamCbr');
  const primaryTypeSelect = document.querySelector('.output-row [data-output-field="output_type"]');
  if (!cbrInput || !primaryTypeSelect) return;
  const type = primaryTypeSelect.value || 'udp-vbr';
  if (type === 'udp-cbr' || type === 'udp-vbr') {
    primaryTypeSelect.value = cbrInput.checked ? 'udp-cbr' : 'udp-vbr';
  }
  updateOutputHints();
}

// V673: only the existing opt-in IP copy/UDP-CBR clock policy is exposed.
function ipSourceClockEligible(input, inputMode, transcode, cbr, udpCbr, testPattern, bitrate) {
  const uri=String(input||'').trim().toLowerCase();
  const rate=Number(bitrate);
  return /^(srt|https?):\/\//.test(uri) && inputMode!=='hls' &&
    !/^https?:\/\/.*\.m3u8(?:[?#]|$)/.test(uri) &&
    !transcode && cbr && udpCbr && !testPattern &&
    Number.isInteger(rate) && rate>=100 && rate<=100000;
}
function updateIpSourcePcrVisibility() {
  const row=document.getElementById('streamIpSourceClockRow');
  const control=document.getElementById('streamIpSourceClock');
  if (!row || !control) return;
  const eligible=ipSourceClockEligible(
    document.getElementById('streamInput')?.value,
    document.getElementById('streamInputMode')?.value,
    document.getElementById('streamTranscodeEnabled')?.checked===true,
    document.getElementById('streamCbr')?.checked===true,
    Array.from(document.querySelectorAll('.output-row [data-output-field="output_type"]')).some(o=>o.value==='udp-cbr'),
    document.getElementById('streamTestPattern')?.checked===true,
    document.getElementById('streamBitrate')?.value);
  row.hidden=!eligible;
  row.style.display=eligible?'':'none';
  control.disabled=!eligible;
}
function resolveIpSourceClockPreference(saved, rawRate, eligible, checked) {
  const mode=decodeWisiCbrProfile(rawRate).mode;
  if (!eligible) return {enabled:saved===true,mode};
  if (!checked) return {enabled:false,mode:'fixed'};
  // Keep the existing marker. The checked flag activates the server policy
  // without changing the carrier, so ordinary saves do not restart the tile.
  return {enabled:true,mode};
}

function updateOutputHints() {
  const rows = [...document.querySelectorAll('.output-row')];
  const cbrRow = document.getElementById('streamCbrRow');
  const cbrInput = document.getElementById('streamCbr');
  rows.forEach(row => {
    const type = row.querySelector('[data-output-field="output_type"]')?.value || 'udp-cbr';
    const outputMode = row.querySelector('[data-output-field="output_mode"]')?.value || 'listener';
    const hostLabel = row.querySelector('[data-output-host-label]');
    const portLabel = row.querySelector('[data-output-port-label]');
    const host = row.querySelector('[data-output-field="output_host"]');
    const port = row.querySelector('[data-output-field="output_port"]');
    const modeRow = row.querySelector('[data-output-field="output_mode"]')?.closest('.form-row');
    if (!hostLabel || !portLabel || !host || !port) return;
    if (modeRow) modeRow.style.display = type === 'srt' ? '' : 'none';
    const srtOptions = row.querySelector('.srt-output-options');
    if (srtOptions) srtOptions.style.display = type === 'srt' ? 'grid' : 'none';
    if (type === 'http' || type === 'hls') {
      hostLabel.textContent = 'Адрес для ссылки';
      portLabel.textContent = type === 'hls' ? 'HLS порт' : 'HTTP порт';
      port.disabled = false;
      port.placeholder = String(state.http_port || 9000);
      host.placeholder = 'IP интерфейса или DNS';
    } else if (type === 'rtp') {
      hostLabel.textContent = 'RTP IP / мультикаст';
      portLabel.textContent = 'RTP порт';
      port.disabled = false;
      host.placeholder = '239.0.0.1';
    } else if (type === 'srt') {
      hostLabel.textContent = outputMode === 'caller' ? 'SRT сервер' : 'SRT host для ссылки';
      portLabel.textContent = 'SRT порт';
      port.disabled = false;
      port.placeholder = '7001';
      if (!Number(port.value || 0)) port.value = '7001';
      host.placeholder = outputMode === 'caller' ? 'server.example.com или IP' : '0.0.0.0 для listener';
      // Preserve every manually configured host when the mode changes.
      // For listener auto-advertise, use the explicit Auto checkbox.
    } else if (type === 'rtsp') {
      hostLabel.textContent = 'RTSP сервер';
      portLabel.textContent = 'RTSP порт';
      port.disabled = false;
      host.placeholder = 'rtsp://server/app/name или IP сервера';
      // A manually entered RTSP endpoint is never silently replaced.
    } else if (type === 'youtube') {
      hostLabel.textContent = 'YouTube key / URL';
      portLabel.textContent = 'Порт';
      port.disabled = true;
      host.placeholder = 'xxxx-xxxx-xxxx-xxxx или rtmp://a.rtmp.youtube.com/live2/...';
    } else if (type === 'rtmp') {
      hostLabel.textContent = 'RTMP URL / host';
      portLabel.textContent = 'RTMP порт';
      port.disabled = false;
      host.placeholder = 'rtmp://server/app/key или server.example.com';
    } else {
      hostLabel.textContent = 'Мультикаст / UDP IP';
      portLabel.textContent = 'UDP порт';
      port.disabled = false;
      host.placeholder = '239.0.0.1';
    }
    const autoHost = row.querySelector('[data-output-auto-host]');
    const autoRow = row.querySelector('[data-output-auto-host-row]');
    const canAdvertiseAuto = type === 'http' || type === 'hls' ||
      (type === 'srt' && outputMode === 'listener');
    if (autoRow) autoRow.style.display = canAdvertiseAuto ? '' : 'none';
    if (autoHost) autoHost.checked = canAdvertiseAuto && outputHostIsAuto(host.value);
    host.readOnly = Boolean(autoHost?.checked);
  });
  if (cbrInput && cbrRow) {
    const primaryType = rows[0]?.querySelector('[data-output-field="output_type"]')?.value || 'udp-cbr';
    const udpMode = primaryType === 'udp-cbr' || primaryType === 'udp-vbr';
    const networkCbrMode = primaryType === 'http' || primaryType === 'hls' || primaryType === 'srt';
    const cbrSupported = udpMode || networkCbrMode;
    if (udpMode) cbrInput.checked = primaryType === 'udp-cbr';
    if (!cbrSupported) cbrInput.checked = false;
    cbrInput.disabled = !cbrSupported;
    cbrRow.style.display = '';
    const bitrateInput = document.getElementById('streamBitrate');
    if (bitrateInput) bitrateInput.disabled = !cbrSupported || !cbrInput.checked;
    const hint = cbrRow.querySelector('small');
    if (hint) hint.textContent = networkCbrMode
      ? 'CBR MPEG-TS для HTTP/HLS/SRT: NULL stuffing + PAT/PMT/PCR; HTTP/SRT дополнительно синхронизируются по PCR.'
      : (udpMode ? 'UDP CBR использует StableUdpOutput; UDP VBR следует входному битрейту.' : 'CBR для этого типа выхода не применяется.');
  }
  updateIpSourcePcrVisibility();
  syncOutputHostWithInterface();
}
function outputInterfaceChanged(select) {
  // The selected NIC controls routing/binding, never the stream destination
  // or the explicitly entered advertised link hostname.
  void select;
}
function syncOutputHostWithInterface() {
  const iface = document.getElementById('streamInterface')?.value || '';
  const primaryInterface = document.querySelector('.output-row[data-output-index="0"] [data-output-field="interface_address"]');
  if (primaryInterface) primaryInterface.value = iface;
}
function markOutputHostManual(input) {
  const row = input?.closest('.output-row');
  const auto = row?.querySelector('[data-output-auto-host]');
  if (auto) auto.checked = false;
}
function toggleOutputAutoHost(checkbox) {
  const row = checkbox?.closest('.output-row');
  const host = row?.querySelector('[data-output-field="output_host"]');
  if (!host) return;
  if (checkbox.checked) {
    row.dataset.manualOutputHost = host.value;
    host.value = '0.0.0.0';
  } else {
    host.value = row.dataset.manualOutputHost ||
      window.location.hostname || '127.0.0.1';
  }
  host.readOnly = checkbox.checked;
}
function saveSettings() {
  const httpPortInput = document.getElementById('httpPort');
  const httpPort = httpPortInput ? Number(httpPortInput.value || 9000) : state.http_port;
  const previousHttpPort = Number(state.http_port || window.location.port || 9000);
  const payload = {
    login: document.getElementById('login')?.value || state.login,
    server_name: document.getElementById('serverName')?.value || state.server_name,
    telegram_token: document.getElementById('telegramToken')?.value || state.telegram_token,
    telegram_chat_id: document.getElementById('telegramChatId')?.value || state.telegram_chat_id,
    http_port: httpPort,
    language,
    srt_vps_vds_optimization: document.getElementById('srtVpsVdsOptimization')
      ? document.getElementById('srtVpsVdsOptimization').checked
      : Boolean(state.srt_vps_vds_optimization),
    streams: state.streams
  };
  const password = document.getElementById('password')?.value;
  if (password) payload.password = password;
  fetch('/api/save-config', {method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)})
    .then(async response => {
      let data = {}; try { data = await response.json(); } catch (_) {}
      if (!response.ok || data.result === 'error') throw new Error(data.error || `HTTP ${response.status}`);
      if (httpPortInput && httpPort && httpPort !== previousHttpPort) {
        const nextUrl = new URL(window.location.href);
        nextUrl.port = String(httpPort);
        setTimeout(() => { window.location.href = nextUrl.toString(); }, 400);
        return;
      }
      closeModal();
      fetchState();
    })
    .catch(error => uiError(error?.message || error));
}
function saveStream(id) {
  const hlsDurationRaw=String(document.getElementById('streamHlsSegmentDuration')?.value ?? '0').trim();
  const hlsCountRaw=String(document.getElementById('streamHlsSegmentCount')?.value ?? '0').trim();
  const hlsDuration=Number(hlsDurationRaw);
  const hlsCount=Number(hlsCountRaw);
  if (hlsDurationRaw==='' || !Number.isInteger(hlsDuration) ||
      hlsDuration<0 || hlsDuration>10 ||
      hlsCountRaw==='' || !Number.isInteger(hlsCount) ||
      hlsCount<0 || (hlsCount>0 && hlsCount<3) || hlsCount>30) {
    uiError(subtitleUiTriText(
      'HLS: длительность — 0 или 1–10 секунд, количество — 0 или 3–30.',
      'HLS: duration must be 0 or 1–10 seconds; count 0 or 3–30.',
      'HLS: trajanje 0 ili 1–10 sekundi; broj 0 ili 3–30.'));
    return;
  }
  const outputs = collectOutputRows();
  const primaryOutput = outputs[0] || {output_type:'udp-cbr', output_mode:'listener', output_host:'127.0.0.1', output_port:1234};
  const cbrCheckbox = document.getElementById('streamCbr');
  let selectedOutputType = primaryOutput.output_type;
  const primaryUdp = selectedOutputType === 'udp-cbr' || selectedOutputType === 'udp-vbr';
  if (primaryUdp && cbrCheckbox) {
    selectedOutputType = cbrCheckbox.checked ? 'udp-cbr' : 'udp-vbr';
    primaryOutput.output_type = selectedOutputType;
    if (outputs.length) outputs[0].output_type = selectedOutputType;
  }
  const selectedCbr = selectedOutputType === 'udp-cbr'
    ? true
    : (selectedOutputType === 'udp-vbr' ? false : Boolean(cbrCheckbox?.checked));
  let selectedInputMode = document.getElementById('streamInputMode').value;
  rebuildDvbInputUriFromFields();
  const selectedCaMode = document.getElementById('streamCaMode')?.value || 'fta';
  let selectedInputUri = document.getElementById('streamInput').value.trim();
  let selectedConditionalAccessClient = '';
  if (selectedCaMode === 'ciplus') {
    const vdrHost = document.getElementById('streamVdrHost')?.value.trim() || '';
    const vdrPort = Number(document.getElementById('streamVdrPort')?.value || 3000);
    const vdrChannel = document.getElementById('streamVdrChannel')?.value.trim() || '';
    selectedInputUri = buildVdrCiPlusUri(vdrHost, vdrPort, vdrChannel);
    if (!selectedInputUri) {
      uiError('DVB-CI+: укажите VDR host и номер/ID канала.');
      return;
    }
    selectedInputMode = 'vdr';
  } else {
    if (selectedInputUri.toLowerCase().startsWith('vdr://')) {
      uiError('Для vdr:// выберите режим DVB-CI+ / VDR или замените основной URL.');
      return;
    }
    if (selectedInputMode === 'vdr') selectedInputMode = 'auto';
    if (selectedCaMode === 'icam') {
      if (!selectedInputUri.toLowerCase().startsWith('dvb://')) {
        uiError('iCAM / Newcamd доступен только для native DVB-S/S2 входа dvb://.');
        return;
      }
      selectedConditionalAccessClient = document.getElementById('streamConditionalAccessClient')?.value || '';
      if (!selectedConditionalAccessClient) {
        uiError('iCAM / Newcamd: выберите CAM client.');
        return;
      }
    }
  }
  let hardwareCiDevice=-1,hardwareCiLimit=1,hardwareCiSlot=0,hardwareCiAssignment='inherit',hardwareCiPriority=-1,hardwareCiWait=-1;
  if(selectedCaMode==='hardwareci'){
    hardwareCiDevice=Number(document.getElementById('streamHardwareCiDevice')?.value);
    hardwareCiLimit=Number(document.getElementById('streamHardwareCiLimit')?.value);
    hardwareCiSlot=Number(document.getElementById('streamHardwareCiSlot')?.value);
    hardwareCiAssignment=document.getElementById('streamHardwareCiAssignment')?.value||'inherit';
    hardwareCiPriority=Number(document.getElementById('streamHardwareCiPriority')?.value);
    hardwareCiWait=Number(document.getElementById('streamHardwareCiWait')?.value);
    if(!['inherit','manual','auto'].includes(hardwareCiAssignment)||![-1,0,1,2].includes(hardwareCiPriority)||!Number.isInteger(hardwareCiWait)||hardwareCiWait< -1||hardwareCiWait>120){uiError('Hardware CI configuration: invalid assignment, priority or wait');return;}
    if(!Number.isInteger(hardwareCiSlot)||hardwareCiSlot<0||hardwareCiSlot>31){uiError('Hardware CI slot: 0–31');return;}
    if(!Number.isInteger(hardwareCiLimit)||hardwareCiLimit<1||hardwareCiLimit>16){uiError(graphicsText('Лимит CAM: 1–16','CAM limit: 1–16','CAM limit: 1–16','CAM-Limit: 1–16'));return;}
    const sid=Number(document.getElementById('streamInputServiceId')?.value);
    if(!selectedInputUri.toLowerCase().startsWith('dvb://')||!Number.isInteger(hardwareCiDevice)||hardwareCiDevice<0||hardwareCiDevice>255||!Number.isInteger(sid)||sid<1||sid>65535||document.getElementById('streamBackupInput')?.value.trim()||document.getElementById('streamTestPattern')?.checked){
      uiError(graphicsText('Hardware CI: требуется DVB-вход, номер CA 0–255, входной SID 1–65535, без резервного входа и тестового сигнала.','Hardware CI requires DVB, CA index 0–255, input SID 1–65535, no backup or test pattern.','Hardware CI zahtijeva DVB, CA indeks 0–255 i SID 1–65535, bez rezervnog ulaza.','Hardware CI benötigt DVB, CA-Index 0–255 und SID 1–65535, ohne Backup oder Testbild.'));return;
    }
  }
  const ecmRaw = String(document.getElementById('streamCaEcmPid')?.value ?? '-1').trim();
  const caEcmPid = Number(ecmRaw);
  if (ecmRaw === '' || !Number.isInteger(caEcmPid) || caEcmPid < -1 || caEcmPid > 8190) {
    uiError(streamEcmUiText('ECM PID: используйте -1, 0 или число от 1 до 8190.',
      'ECM PID: use -1, 0, or an integer from 1 to 8190.',
      'ECM PID: unesite -1, 0 ili cijeli broj od 1 do 8190.',
      'ECM-PID: -1, 0 oder eine ganze Zahl von 1 bis 8190 eingeben.'));
    return;
  }
  const activationMode = document.getElementById('streamActivationMode')?.value === 'ondemand' ? 'ondemand' : 'online';
  if (activationMode === 'ondemand' && !outputs.some(output => ['http','hls'].includes(String(output.output_type || '').toLowerCase()))) {
    uiError('OnDemand требует хотя бы один выход HTTP или HLS, где сервер может определить подключение клиента.');
    return;
  }
  const subtitleChoice = document.getElementById('streamDvbSubtitlesTrack');
  const selectedSubtitleTrack = subtitleChoice?.value || 'auto';
  if (selectedSubtitleTrack !== 'auto' &&
      !/^[0-9]{1,4}:[a-z]{3}:[0-9]{1,5}$/.test(selectedSubtitleTrack)) {
    uiError(subtitleUiTriText('Некорректная DVB-дорожка.',
      'Invalid DVB subtitle track.', 'Neispravan DVB titl.'));
    return;
  }
  const subtitleLang = selectedSubtitleTrack === 'auto'
    ? 'auto'
    : selectedSubtitleTrack.split(':')[1];
  const existingCbrStream=(state.streams||[]).find(s=>s.id===id);
  const ipClockControl=document.getElementById('streamIpSourceClock');
  const ipClock=resolveIpSourceClockPreference(
    existingCbrStream?.ip_source_pcr_passthrough,
    existingCbrStream?.target_bitrate,
    Boolean(ipClockControl && !ipClockControl.disabled && ipSourceClockEligible(
      selectedInputUri, selectedInputMode,
      document.getElementById('streamTranscodeEnabled')?.checked===true,
      selectedCbr, outputs.some(o=>o.output_type==='udp-cbr'),
      document.getElementById('streamTestPattern')?.checked===true,
      document.getElementById('streamBitrate').value)),
    ipClockControl?.checked===true);
  let encodedCbrBitrate=0;
  try {
    encodedCbrBitrate=encodeWisiCbrTargetBitrate(
      document.getElementById('streamBitrate').value,
      existingCbrStream?.target_bitrate,
      ipClock.mode,
      document.getElementById('streamCbrStartupMs').value);
  } catch(error) {
    uiError(subtitleUiTriText(
      'CBR: проверьте битрейт и стартовый буфер.',
      'CBR: check bitrate and startup buffer.',
      'CBR: provjerite bitrate i početni međuspremnik.'));
    return;
  }
  const payload = {
    id: id,
    name: document.getElementById('streamName').value,
    input_uri: selectedInputUri,
    output_type: selectedOutputType,
    output_mode: primaryOutput.output_mode,
    output_host: primaryOutput.output_host,
    output_port: primaryOutput.output_port,
    additional_outputs: outputs.slice(1),
    backup_input_uri: document.getElementById('streamBackupInput').value.trim(),
    backup_input_type: document.getElementById('streamBackupInputType').value,
    backup_file_loop: document.getElementById('streamBackupInputType').value === 'file' && document.getElementById('streamBackupFileLoop').checked,
    interface_address: document.getElementById('streamInterface').value,
    input_interface_address: document.getElementById('streamInputInterface').value,
    input_mode: selectedInputMode,
    srt_input_latency_ms: Math.max(20, Math.min(60000, Number(document.getElementById('streamSrtInputLatency')?.value || 120))),
    srt_input_passphrase: document.getElementById('streamSrtInputPassphrase')?.value || '',
    srt_input_streamid: document.getElementById('streamSrtInputStreamId')?.value || '',
    srt_input_pbkeylen: Number(document.getElementById('streamSrtInputPbKeyLen')?.value || 16),
    srt_output_latency_ms: Number(primaryOutput.srt_latency_ms || 120),
    srt_output_passphrase: primaryOutput.srt_passphrase || '',
    srt_output_streamid: primaryOutput.srt_streamid || '',
    srt_output_pbkeylen: Number(primaryOutput.srt_pbkeylen || 16),
    hls_access_key_mode: document.getElementById('streamHlsAccessKeyMode').value,
    hls_access_key_name: document.getElementById('streamHlsAccessKeyName').value,
    hls_access_key_value: document.getElementById('streamHlsAccessKeyValue').value,
    hls_user_agent: document.getElementById('streamHlsUserAgent').value,
    stream_auth_mode: document.getElementById('streamAuthMode')?.value || 'inherit',
    test_pattern: document.getElementById('streamTestPattern').checked,
    activation_mode: activationMode,
    auto_start: activationMode === 'online' && document.getElementById('streamAutoStart').checked,
    remap_enabled: document.getElementById('streamRemapEnabled').checked,
    cbr: selectedCbr,
    target_bitrate: encodedCbrBitrate,
    transcode_enabled: state.transcoder?.available === true && document.getElementById('streamTranscodeEnabled').checked,
    transcode_resolution: document.getElementById('streamTranscodeResolution').value,
    transcode_video_codec: document.getElementById('streamTranscodeVideoCodec').value,
    transcode_video_encoder: document.getElementById('streamTranscodeVideoEncoder').value,
    intel_preset_mode: document.getElementById('streamIntelPresetMode')?.value || 'auto',
    transcode_profile_mode: document.getElementById('streamTranscodeProfileMode')?.value || 'auto',
    transcode_video_decoder: document.getElementById('streamTranscodeVideoDecoder').value,
    transcode_fps: Number(document.getElementById('streamTranscodeFps')?.value || 25),
    transcode_deinterlace: document.getElementById('streamTranscodeDeinterlace')?.checked !== false,
    transcode_deinterlace_mode: document.getElementById('streamTranscodeDeinterlaceMode')?.value || 'legacy',
    transcode_multibitrate_enabled: document.getElementById('streamTranscodeMultibitrate')?.checked === true,
    hls_segment_duration: hlsDuration,
    hls_segment_count: hlsCount,
    hls_archive_enabled: document.getElementById('streamHlsArchiveEnabled')?.checked === true,
    hls_archive_hours: Math.max(1, Math.min(168, Number(document.getElementById('streamHlsArchiveHours')?.value || 24))),
    hls_archive_path: document.getElementById('streamHlsArchivePath')?.value.trim() || '/var/lib/dvbstreamer5/archive',
    hls_container: document.getElementById('streamHlsContainer')?.value || 'mpegts',
    hls_encryption: document.getElementById('streamHlsEncryption')?.value || 'none',
    hls_encryption_key_uri: document.getElementById('streamHlsEncryptionKeyUri')?.value.trim() || 'key.bin',
    hls_encryption_key_hex: document.getElementById('streamHlsEncryptionKeyHex')?.value.trim() || '',
    transcode_video_bitrate: Number(document.getElementById('streamTranscodeBitrate').value) * 1000,
    transcode_audio_codec: document.getElementById('streamTranscodeAudioCodec').value,
    transcode_audio_bitrate: Number(document.getElementById('streamTranscodeAudioBitrate').value),
    audio_pid: Number(document.getElementById('streamAudioPid').value),
    input_audio_pid: Number(document.getElementById('streamInputAudioPid')?.value||0),
    video_pid: Number(document.getElementById('streamVideoPid').value),
    input_service_id: Number(document.getElementById('streamInputServiceId').value),
    http_ts_input_jitter_enabled: document.getElementById('streamHttpTsJitterEnabled')?.checked === true,
    // Preserve the saved policy for ineligible channels; apply only explicit
    // per-tile source-clock preferences on eligible IP copy/UDP-CBR channels.
    ip_source_pcr_passthrough: ipClock.enabled,
    dvb_source_pcr_pacing: existingCbrStream?.dvb_source_pcr_pacing === true,
    service_id: Number(document.getElementById('streamServiceId').value),
    service_name: document.getElementById('streamServiceName').value,
    service_provider: document.getElementById('streamProvider').value,
    epg_enabled: document.getElementById('streamEpgEnabled')?.checked === true,
    epg_eit_output: document.getElementById('streamEpgEitOutput')?.checked === true,
    dvb_subtitles_enabled: document.getElementById('streamDvbSubtitlesEnabled')?.checked === true,
    dvb_subtitles_language: subtitleLang,
    dvb_subtitles_track: selectedSubtitleTrack,
    epg_days: Math.max(1, Math.min(7, Number(document.getElementById('streamEpgDays')?.value || 3))),
    epg_mode: document.getElementById('streamEpgMode')?.value || 'auto',
    tvg_id: String(document.getElementById('streamTvgId')?.value || '').trim().slice(0,128),
    xmltv_source_id: document.getElementById('streamXmltvSourceId')?.value || '',
    xmltv_channel_id: document.getElementById('streamXmltvChannelId')?.value.trim() || '',
    conditional_access_client: selectedConditionalAccessClient,
    hardware_ci_device: hardwareCiDevice,
    hardware_ci_limit: hardwareCiLimit,
    hardware_ci_slot: hardwareCiSlot,
    hardware_ci_assignment: hardwareCiAssignment,
    hardware_ci_priority: hardwareCiPriority,
    hardware_ci_wait_seconds: hardwareCiWait,
    ca_ecm_pid: caEcmPid
  };
  const existingIndex = state.streams.findIndex(s=>s.id===id);
  if (existingIndex >= 0) {
    state.streams[existingIndex] = payload;
  } else {
    state.streams.push(payload);
  }
  const savePayload = {
    login: state.login,
    server_name: state.server_name,
    // Telegram credentials belong to server settings, not stream editing.
    // Omit them entirely; the API retains the already configured values.
    http_port: state.http_port,
    language,
    streams: state.streams
  };
  fetch('/api/save-config', {method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(savePayload)})
    .then(async response => {
      let data = {}; try { data = await response.json(); } catch (_) {}
      if (!response.ok || data.result === 'error') throw new Error(data.error || `HTTP ${response.status}`);
      closeModal();
      fetchState();
    })
    .catch(error => { uiError(error?.message || error); fetchState(); });
}
function setCopyButtonState(button, className) {
  if (!button) return;
  button.classList.remove('copied', 'copy-error');
  button.classList.add(className);
  clearTimeout(button.copyStateTimer);
  button.copyStateTimer = setTimeout(() => {
    button.classList.remove('copied', 'copy-error');
  }, 1400);
}
function fallbackCopyText(text) {
  const input = document.createElement('textarea');
  input.value = text;
  input.setAttribute('readonly', '');
  input.style.position = 'fixed';
  input.style.left = '-9999px';
  input.style.top = '0';
  document.body.appendChild(input);
  input.focus();
  input.select();
  let ok = false;
  try {
    ok = document.execCommand('copy');
  } finally {
    document.body.removeChild(input);
  }
  return ok;
}
function copyLink(text, button) {
  const onSuccess = () => setCopyButtonState(button, 'copied');
  const onError = () => {
    if (fallbackCopyText(text)) {
      onSuccess();
    } else {
      setCopyButtonState(button, 'copy-error');
    }
  };

  if (navigator.clipboard && window.isSecureContext) {
    navigator.clipboard.writeText(text).then(onSuccess).catch(onError);
  } else {
    onError();
  }
}
function copyStreamLinks(id, button) {
  const stream = (state.streams || []).find(item => item.id === id);
  if (!stream) return;
  const text = streamLinks(stream).map(link => link.url).join('\n') || stream.vlc_link || '';
  copyLink(text, button);
}
const qualityPeriods = [
  {label:'Месяц', seconds:2592000},
  {label:'Неделя', seconds:604800},
  {label:'День', seconds:86400},
  {label:'Пол дня', seconds:43200},
  {label:'5 часов', seconds:18000},
  {label:'1 час', seconds:3600},
  {label:'30 минут', seconds:1800},
  {label:'10 минут', seconds:600},
  {label:'Минута', seconds:60}
];
const qualityRefreshOptions = [
  {label:'Выкл', ms:0},
  {label:'2 сек', ms:2000},
  {label:'5 сек', ms:5000},
  {label:'10 сек', ms:10000},
  {label:'30 сек', ms:30000}
];
function storedQualityRefreshMs() {
  const stored = localStorage.getItem('dvbstreamer5-quality-refresh-ms');
  const value = stored === null ? 2000 : Number(stored);
  return qualityRefreshOptions.some(option => option.ms === value) ? value : 2000;
}
let qualityChart = {
  streamId:'', period:3600, samples:[], points:[], outputs:[],
  selectedOutputIndex:0, lastData:null,
  refreshMs:storedQualityRefreshMs(), timer:null
};
function stopQualityAutoRefresh() {
  clearInterval(qualityChart.timer);
  qualityChart.timer = null;
}
function restartQualityAutoRefresh() {
  stopQualityAutoRefresh();
  if (!qualityChart.streamId || !qualityChart.refreshMs) return;
  qualityChart.timer = setInterval(() => {
    if (!document.hidden) loadQualityHistory(qualityChart.streamId, qualityChart.period);
  }, qualityChart.refreshMs);
}
function setQualityAutoRefresh(ms) {
  qualityChart.refreshMs = qualityRefreshOptions.some(option => option.ms === ms) ? ms : 0;
  localStorage.setItem('dvbstreamer5-quality-refresh-ms', String(qualityChart.refreshMs));
  restartQualityAutoRefresh();
}
function qualityColor(level) {
  return {ok:'#17c261', warn:'#ffbd4a', error:'#ff5f5f', offline:'#7c879b'}[level] || '#9aa3b1';
}
function formatTime(ts, period) {
  const date = new Date(ts * 1000);
  if (period >= 86400) {
    return date.toLocaleDateString([], {day:'2-digit', month:'2-digit'}) + ' ' +
      date.toLocaleTimeString([], {hour:'2-digit', minute:'2-digit'});
  }
  return date.toLocaleTimeString([], {hour:'2-digit', minute:'2-digit', second: period <= 600 ? '2-digit' : undefined});
}
function qualityOutputLabel(output, index) {
  const type = normalizedOutputType(output).toUpperCase();
  const host = String(output?.output_host || '');
  const port = Number(output?.output_port || 0);
  const endpoint = host && port ? `${host}:${port}` : (host || (port ? String(port) : ''));
  return `Выход ${index + 1}: ${type}${endpoint ? ` ${endpoint}` : ''}`;
}
function qualityOutputKbps(sample, output) {
  const type = normalizedOutputType(output);
  const cbrOutput = type === 'udp-cbr' ||
    ((type === 'http' || type === 'hls' || type === 'srt') && !!output?.cbr);
  const target = Number(sample?.target_kbps || 0);
  if (cbrOutput && target > 0) return target;
  return Number(sample?.output_kbps || 0);
}
function storedQualityOutputIndex(id, count) {
  const value = Number(localStorage.getItem(`dvbstreamer5-quality-output-${id}`));
  return Number.isInteger(value) && value >= 0 && value < count ? value : 0;
}
function setQualityOutputIndex(index) {
  const count = Math.max(1, qualityChart.outputs?.length || 0);
  const selected = Math.max(0, Math.min(count - 1, Number.isFinite(index) ? Math.trunc(index) : 0));
  qualityChart.selectedOutputIndex = selected;
  if (qualityChart.streamId) {
    localStorage.setItem(`dvbstreamer5-quality-output-${qualityChart.streamId}`, String(selected));
  }
  const select = document.getElementById('qualityOutputSelect');
  if (select && Number(select.value) !== selected) select.value = String(selected);
  if (qualityChart.lastData) drawQualityChart(qualityChart.lastData);
}
function openQualityModal(id, periodSeconds=3600) {
  const stream = state.streams.find(s=>s.id===id);
  if (!stream) return;
  const outputs = outputConfigsForStream(stream);
  stopQualityAutoRefresh();
  qualityChart.streamId = id;
  qualityChart.period = periodSeconds;
  qualityChart.outputs = outputs;
  qualityChart.selectedOutputIndex = storedQualityOutputIndex(id, Math.max(1, outputs.length));
  qualityChart.lastData = null;
  document.getElementById('modalContent').className = 'modal-content quality-modal';
  const tabs = qualityPeriods.map(p=>`<button class="${p.seconds===periodSeconds?'active':''}" onclick="loadQualityHistory('${id}', ${p.seconds})">${p.label}</button>`).join('');
  const refreshOptions = qualityRefreshOptions.map(option => `<option value="${option.ms}" ${option.ms===qualityChart.refreshMs?'selected':''}>${option.label}</option>`).join('');
  const outputOptions = (outputs.length ? outputs : [{output_type:'udp', output_host:'', output_port:0, cbr:false}])
    .map((output, index) => `<option value="${index}" ${index===qualityChart.selectedOutputIndex?'selected':''}>${escapeHtmlValue(qualityOutputLabel(output, index))}</option>`).join('');
  document.getElementById('modalContent').innerHTML = modalCloseButton() + `
    <div class="quality-head">
      <div class="quality-title">
        <h2>Качество потока</h2>
        <small>${escapeHtmlValue(stream.name || stream.id)}</small>
      </div>
      <div class="quality-toolbar">
        <label class="quality-output-select"><span>Исходящий поток</span><select id="qualityOutputSelect" onchange="setQualityOutputIndex(Number(this.value))">${outputOptions}</select></label>
        <div class="period-tabs">${tabs}</div>
        <label class="quality-refresh"><span>Автообновление</span><select onchange="setQualityAutoRefresh(Number(this.value))">${refreshOptions}</select></label>
      </div>
    </div>
    <div id="qualityCharts" class="quality-charts"></div>
    <div class="quality-decode">
      <strong>Расшифровка</strong>
      <span><i class="quality-line quality-input"></i> Зеленый — входной bitrate по левой шкале Mbit/s.</span>
      <span><i class="quality-line quality-output"></i> Синий — bitrate выбранного исходящего потока по левой шкале Mbit/s.</span>
      <span><i class="quality-line quality-input-cc"></i> Оранжевые столбцы — количество входных CC-errors за интервал истории по правой шкале.</span>
      <span><i class="quality-line quality-output-cc"></i> Розовые столбцы — CC-errors общего выходного MPEG-TS до разветвления за интервал истории.</span>
      <span>CC-errors считаются по накопительным счетчикам между соседними точками истории; ошибки внутри 30-секундного интервала больше не теряются.</span>
      <span>Клик по графику копирует картинку графика.</span>
    </div>
    <div id="qualityCopyNotice" class="quality-copy"></div>
    <div id="qualityDetails" class="quality-details"></div>
    <div id="qualityErrors" class="quality-errors"></div>
    <div class="modal-actions">
      <button class="button-secondary" onclick="closeModal()">Закрыть</button>
    </div>
  `;
  updateHeaderHeight();
  document.getElementById('modal').classList.add('active', 'quality-open');
  loadQualityHistory(id, periodSeconds);
  restartQualityAutoRefresh();
}
function normalizedQualitySamples(data) {
  const byTimestamp = new Map();
  (Array.isArray(data?.samples) ? data.samples : []).forEach(sample => {
    const ts = Number(sample?.ts || 0);
    if (ts > 0) byTimestamp.set(ts, sample);
  });
  const live = data?.live_sample;
  if (live && Number(live.ts || 0) > 0) {
    // The live point intentionally replaces a retained point from the same
    // second. Otherwise it extends the graph exactly to generated_at.
    byTimestamp.set(Number(live.ts), live);
  }
  return [...byTimestamp.values()].sort((a, b) => Number(a.ts || 0) - Number(b.ts || 0));
}
function loadQualityHistory(id, periodSeconds) {
  qualityChart.period = periodSeconds;
  fetch(`/api/quality-history?id=${encodeURIComponent(id)}&period=${periodSeconds}`, {cache:'no-store'})
    .then(r=>r.json())
    .then(data=>{
      data.samples = normalizedQualitySamples(data);
      qualityChart.samples = data.samples;
      qualityChart.lastData = data;
      renderQualityTabs(periodSeconds);
      drawQualityChart(data);
    })
    .catch(error => console.warn('DVBStreamer5 quality history refresh failed:', error));
}
function renderQualityTabs(periodSeconds) {
  document.querySelectorAll('.period-tabs button').forEach((button, index) => {
    button.classList.toggle('active', qualityPeriods[index]?.seconds === periodSeconds);
  });
}
function ensureQualityChartBoard(output, index) {
  const host = document.getElementById('qualityCharts');
  if (!host) return null;
  const signature = JSON.stringify({
    index,
    type: normalizedOutputType(output),
    mode: output?.output_mode || '',
    host: output?.output_host || '',
    port: Number(output?.output_port || 0),
    iface: output?.interface_address || ''
  });
  if (host.dataset.signature !== signature) {
    host.dataset.signature = signature;
    host.innerHTML = `
      <div class="quality-output-chart">
        <div class="quality-output-chart-head">
          <strong>${escapeHtmlValue(qualityOutputLabel(output, index))}</strong>
          <span>${index === 0 ? 'Основной выход' : 'Дополнительный выход'}</span>
        </div>
        <div class="quality-board">
          <canvas id="qualityCanvas" width="1160" height="320" data-quality-output-index="${index}"></canvas>
        </div>
      </div>`;
  }
  return document.getElementById('qualityCanvas');
}
function drawQualityChart(data) {
  const details = document.getElementById('qualityDetails');
  const errors = document.getElementById('qualityErrors');
  if (!details || !errors) return;
  const samples = Array.isArray(data.samples) ? data.samples : [];
  const stream = (state.streams || []).find(item => item.id === qualityChart.streamId) || {};
  const outputs = qualityChart.outputs?.length ? qualityChart.outputs : outputConfigsForStream(stream);
  const normalizedOutputs = outputs.length ? outputs : [{output_type:'udp', output_host:'', output_port:0, cbr:false}];
  const selectedIndex = Math.max(0, Math.min(normalizedOutputs.length - 1, qualityChart.selectedOutputIndex || 0));
  qualityChart.selectedOutputIndex = selectedIndex;
  const output = normalizedOutputs[selectedIndex];
  const canvas = ensureQualityChartBoard(output, selectedIndex);
  if (!canvas) return;

  const targetRect = canvas.getBoundingClientRect();
  const targetRatio = window.devicePixelRatio || 1;
  canvas.width = Math.max(640, Math.floor(targetRect.width * targetRatio));
  canvas.height = Math.floor(320 * targetRatio);
  const ctx = canvas.getContext('2d');
  ctx.setTransform(targetRatio, 0, 0, targetRatio, 0, 0);
  const width = canvas.width / targetRatio;
  const height = 320;
  ctx.clearRect(0, 0, width, height);
  const chartLight = document.documentElement.dataset.dashboardTheme === 'light';
  const chartText = chartLight ? '#23364c' : '#cfd8ea';
  const chartAxis = chartLight ? '#42566d' : '#c8d0dc';
  ctx.fillStyle = chartLight ? '#ffffff' : '#0f1622';
  ctx.fillRect(0, 0, width, height);

  const streamName = stream.name || data.id || 'Поток';
  const edgeTime = ts => {
    const date = new Date(ts * 1000);
    const day = String(date.getDate()).padStart(2, '0');
    const month = String(date.getMonth() + 1).padStart(2, '0');
    const hours = String(date.getHours()).padStart(2, '0');
    const minutes = String(date.getMinutes()).padStart(2, '0');
    return `${day}-${month} ${hours}:${minutes}`;
  };
  const formatMbitValue = kbps => {
    if (!kbps) return '0 bit/s';
    const mbps = kbps / 1000;
    const digits = mbps >= 10 ? 2 : 3;
    return `${Number(mbps.toFixed(digits))} Mbit/s`;
  };
  const formatMetricNumber = value => Number(value || 0).toLocaleString('ru-RU', {maximumFractionDigits: 3});
  const statsFor = values => {
    const normalized = values.map(value => Number(value || 0));
    if (!normalized.length) return {last:0, min:0, avg:0, max:0};
    const sum = normalized.reduce((total, value) => total + value, 0);
    return {
      last: normalized[normalized.length - 1],
      min: Math.min(...normalized),
      avg: sum / normalized.length,
      max: Math.max(...normalized)
    };
  };
  const statsRow = (dotClass, name, unit, stats, formatter) => `
    <div class="metric-name"><i class="quality-line ${dotClass}"></i>${name}</div>
    <div class="unit">${unit}</div>
    <div class="value">${formatter(stats.last)}</div>
    <div class="value">${formatter(stats.min)}</div>
    <div class="value">${formatter(stats.avg)}</div>
    <div class="value">${formatter(stats.max)}</div>
  `;

  if (!samples.length) {
    ctx.fillStyle = chartText;
    ctx.font = '700 13px Arial';
    ctx.textAlign = 'center';
    ctx.fillText('История пока пустая. Данные появятся после нескольких обновлений состояния.', width / 2, height / 2);
    canvas.onclick = () => copyQualityChartImage(canvas);
    details.innerHTML = '<div class="quality-card"><strong>Нет данных</strong>История собирается в памяти во время работы приложения.</div>';
    errors.innerHTML = '';
    return;
  }

  qualityChart.points = [];
  const inputBitrateValues = samples.map(s => Number(s.input_kbps || 0));
  const outputBitrateValues = samples.map(sample => qualityOutputKbps(sample, output));
  const inputCcValues = samples.map(s => Number(s.input_cc_errors ?? s.cc_errors ?? 0));
  const outputCcValues = samples.map(s => Number(s.output_cc_errors || 0));

  const left = 74, right = 64, top = 36, bottom = 70;
  const plotW = width - left - right;
  const plotH = height - top - bottom;
  const plotRight = left + plotW;
  const plotBottom = top + plotH;
  const endTs = Number(data.generated_at || Math.floor(Date.now()/1000));
  const startTs = endTs - Number(data.period_seconds || qualityChart.period);
  const bitrateValues = [...inputBitrateValues, ...outputBitrateValues];
  const ccValues = [...inputCcValues, ...outputCcValues];
  const maxBitrateMbit = Math.max(1, ...bitrateValues.map(value => value / 1000));
  const bitrateStep = maxBitrateMbit <= 20 ? 2 : (maxBitrateMbit <= 50 ? 5 : 10);
  const leftMaxMbit = Math.max(bitrateStep, Math.ceil(maxBitrateMbit * 1.12 / bitrateStep) * bitrateStep);
  const maxCcErrors = Math.max(1, ...ccValues);
  const niceAxis = (maxValue, targetTicks) => {
    const rawMax = Math.max(1, Number(maxValue || 0));
    const roughStep = rawMax / Math.max(1, targetTicks);
    const exponent = Math.floor(Math.log10(roughStep));
    const base = Math.pow(10, exponent);
    const fraction = roughStep / base;
    const niceFraction = fraction <= 1 ? 1 : (fraction <= 2 ? 2 : (fraction <= 5 ? 5 : 10));
    const step = niceFraction * base;
    return {max: Math.ceil(rawMax / step) * step, step};
  };
  const rightTickCount = Math.max(4, Math.min(8, Math.floor(plotH / 38)));
  const rightAxis = niceAxis(Math.max(5, maxCcErrors * 1.25), rightTickCount);
  const rightMax = Math.max(5, rightAxis.max);
  const rightStep = Math.max(1, rightAxis.step);

  ctx.fillStyle = chartText;
  ctx.font = '700 13px Arial';
  ctx.textAlign = 'center';
  let titleText = `${state.server_name || 'DVBStreamer5'}: ${streamName} — ${qualityOutputLabel(output, selectedIndex)}`;
  while (ctx.measureText(titleText).width > plotW && titleText.length > 24) {
    titleText = titleText.slice(0, -4) + '...';
  }
  ctx.fillText(titleText, width / 2, 18);

  ctx.lineWidth = 1;
  ctx.strokeStyle = chartLight ? 'rgba(45,70,100,.48)' : 'rgba(255,255,255,.24)';
  ctx.beginPath();
  ctx.moveTo(left, top - 8);
  ctx.lineTo(left, plotBottom);
  ctx.lineTo(plotRight, plotBottom);
  ctx.moveTo(plotRight, top - 8);
  ctx.lineTo(plotRight, plotBottom);
  ctx.stroke();

  ctx.strokeStyle = chartLight ? 'rgba(55,80,112,.17)' : 'rgba(255,255,255,.13)';
  ctx.setLineDash([2, 2]);
  ctx.fillStyle = chartAxis;
  ctx.font = '11px Arial';
  ctx.textAlign = 'right';
  for (let value=0; value<=leftMaxMbit; value+=bitrateStep) {
    const y = plotBottom - (value / leftMaxMbit) * plotH;
    ctx.beginPath();
    ctx.moveTo(left, y);
    ctx.lineTo(plotRight, y);
    ctx.stroke();
    ctx.fillText(value === 0 ? '0 bit/s' : `${value} Mbit/s`, left - 8, y + 4);
  }
  for (let value=0; value<=rightMax + rightStep * .5; value+=rightStep) {
    const y = plotBottom - (value / rightMax) * plotH;
    ctx.fillText(String(Math.round(value)), width - 8, y + 4);
  }

  ctx.textAlign = 'center';
  const tickCount = Math.max(4, Math.min(20, Math.floor(plotW / 64)));
  for (let i=0;i<=tickCount;i++) {
    const correctedX = left + plotW * i / tickCount;
    const ts = startTs + (endTs - startTs) * i / tickCount;
    ctx.beginPath();
    ctx.moveTo(correctedX, top);
    ctx.lineTo(correctedX, plotBottom);
    ctx.stroke();
    const edge = i === 0 || i === tickCount;
    ctx.save();
    ctx.translate(correctedX, height - 10);
    ctx.rotate(-Math.PI / 2);
    ctx.fillStyle = edge ? (chartLight ? '#b83232' : '#ff7f7f') : chartAxis;
    ctx.textAlign = 'left';
    ctx.fillText(edge ? edgeTime(ts) : formatTime(ts, data.period_seconds), 0, 4);
    ctx.restore();
  }
  ctx.setLineDash([]);

  const xFor = ts => left + ((Number(ts) - startTs) / Math.max(1, endTs - startTs)) * plotW;
  const bitrateYFor = kbps => plotBottom - Math.min(Number(kbps || 0) / 1000, leftMaxMbit) / leftMaxMbit * plotH;
  const ccYFor = value => plotBottom - Math.min(Number(value || 0), rightMax) / rightMax * plotH;
  const drawSeries = (values, color, yFor, widthPx=2) => {
    ctx.strokeStyle = color;
    ctx.lineWidth = widthPx;
    ctx.beginPath();
    let started = false;
    samples.forEach((sample, sampleIndex) => {
      const value = Number(values[sampleIndex] ?? 0);
      const x = xFor(sample.ts);
      const y = yFor(value);
      if (!started) { ctx.moveTo(x, y); started = true; } else { ctx.lineTo(x, y); }
    });
    if (started) ctx.stroke();
  };
  const drawCcBars = (values, color, offset) => {
    ctx.fillStyle = color;
    const barWidth = Math.max(3, Math.min(8, plotW / Math.max(40, samples.length * 1.6)));
    samples.forEach((sample, sampleIndex) => {
      const value = Number(values[sampleIndex] ?? 0);
      if (value <= 0) return;
      const x = xFor(sample.ts) + offset;
      const y = ccYFor(value);
      ctx.fillRect(x - barWidth / 2, y, barWidth, Math.max(1, plotBottom - y));
    });
  };

  // CC errors are interval counters, not a continuous signal. Draw bars only;
  // connecting error counts with a line falsely creates ramps between events.
  drawCcBars(inputCcValues, 'rgba(255,159,26,.72)', -2);
  drawCcBars(outputCcValues, 'rgba(255,79,154,.72)', 2);
  drawSeries(inputBitrateValues, '#26ef46', bitrateYFor, 2.5);
  drawSeries(outputBitrateValues, '#36a3ff', bitrateYFor, 2.5);

  samples.forEach((sample, sampleIndex) => {
    const x = xFor(sample.ts);
    const inputY = bitrateYFor(inputBitrateValues[sampleIndex] || 0);
    const outputY = bitrateYFor(outputBitrateValues[sampleIndex] || 0);
    ctx.fillStyle = '#26ef46';
    ctx.beginPath();
    ctx.arc(x, inputY, 2.2, 0, Math.PI * 2);
    ctx.fill();
    ctx.fillStyle = '#36a3ff';
    ctx.beginPath();
    ctx.arc(x, outputY, 2.2, 0, Math.PI * 2);
    ctx.fill();
    qualityChart.points.push({outputIndex:selectedIndex, x, y:(inputY + outputY) / 2, sample});
  });
  canvas.onclick = () => copyQualityChartImage(canvas);

  const inputBitrateStats = statsFor(inputBitrateValues);
  const outputBitrateStats = statsFor(outputBitrateValues);
  const inputCcStats = statsFor(inputCcValues);
  const outputCcStats = statsFor(outputCcValues);
  details.innerHTML = `
    <div class="quality-stats">
      <div></div><div></div><div class="head">посл</div><div class="head">мин</div><div class="head">сред</div><div class="head">макс</div>
      ${statsRow('quality-input', `${streamName} — входной bitrate`, '[input]', inputBitrateStats, formatMbitValue)}
      ${statsRow('quality-output', `${streamName} — ${qualityOutputLabel(output, selectedIndex)}`, `[out ${selectedIndex + 1}]`, outputBitrateStats, formatMbitValue)}
      ${statsRow('quality-input-cc', `${streamName} — входные CC-errors за интервал`, '[input]', inputCcStats, value => formatMetricNumber(value))}
      ${statsRow('quality-output-cc', `${streamName} — выходные CC-errors за интервал (общий TS)`, '[output]', outputCcStats, value => formatMetricNumber(value))}
    </div>
  `;
  const bad = samples.filter(s => s.level !== 'ok' || Number(s.input_cc_errors ?? s.cc_errors ?? 0) > 0 || Number(s.output_cc_errors || 0) > 0).slice(-30).reverse();
  errors.innerHTML = bad.length
    ? bad.map(s => {
        const inputCc = Number(s.input_cc_errors ?? s.cc_errors ?? 0);
        const outputCc = Number(s.output_cc_errors || 0);
        const markerColor = outputCc > 0 ? '#ff4f9a' : (inputCc > 0 ? '#ff9f1a' : qualityColor(s.level));
        return `<div><span style="color:${markerColor}">●</span><span>${formatTime(s.ts, data.period_seconds)}</span><span>${s.message} · CC input: ${inputCc} · CC output: ${outputCc}</span></div>`;
      }).join('')
    : '<div><span style="color:#17c261">●</span><span>За выбранный период входных и выходных CC-errors и других ошибок нет</span></div>';
}

function copyQualityChartImage(canvas) {
  const notice = document.getElementById('qualityCopyNotice');
  const show = message => {
    if (!notice) return;
    notice.textContent = message;
    clearTimeout(notice.copyTimer);
    notice.copyTimer = setTimeout(()=>{ notice.textContent = ''; }, 1800);
  };
  if (!canvas || !navigator.clipboard || !window.ClipboardItem || !window.isSecureContext) {
    show('Браузер не разрешил копировать картинку графика');
    return;
  }
  let item;
  try {
    const png = new Promise((resolve, reject) => {
      canvas.toBlob(blob => blob ? resolve(blob) : reject(new Error('empty canvas image')), 'image/png');
    });
    item = new ClipboardItem({'image/png': png});
  } catch (error) {
    show('Браузер не поддерживает копирование картинки графика');
    return;
  }
  navigator.clipboard.write([item])
    .then(() => show('Картинка графика скопирована в буфер обмена'))
    .catch(() => show('Не удалось скопировать картинку графика'));
}
function loadInterfaces() {
  return fetch('/api/interfaces')
    .then(r=>r.json())
    .then(data=>{ state.interfaces=data; return data; })
    .catch(() => { state.interfaces=[]; return []; });
}
window.onload = () => {
  applyLanguage();
  loadInterfaces();
  statePollLoop();
  metricsPollLoop();
  // Refresh elapsed labels locally without increasing /api/state polling.
  clearInterval(elapsedDisplayTimer);
  elapsedDisplayTimer = setInterval(() => {
    if (!document.hidden) updateElapsedDisplays();
  }, 1000);
};
document.addEventListener('visibilitychange', () => {
  if (document.hidden) return;
  // Refresh immediately after returning to the UI instead of waiting for the
  // long background retry interval. Promise guards collapse any overlap.
  clearTimeout(statePollTimer);
  clearTimeout(metricsPollTimer);
  statePollLoop();
  metricsPollLoop();
  if (qualityChart.streamId && qualityChart.refreshMs) {
    loadQualityHistory(qualityChart.streamId, qualityChart.period);
  }
  updateSatelliteSignal();
});
window.addEventListener('beforeunload', () => {
  clearTimeout(statePollTimer);
  clearTimeout(metricsPollTimer);
  clearInterval(elapsedDisplayTimer);
});

/* Browser preview is installed on existing tile markup, no new buttons or stream restarts. */
/* DVBStreamer5 browser preview: choose an existing HTTP MPEG-TS output,
 * or the private on-demand HTTP session backed by the same channel pipeline.
 * Production SRT/HLS/UDP output configurations are not modified by the UI.
 */
(function (global, factory) {
  var api = factory();
  if (typeof module === 'object' && module.exports) module.exports = api;
  global.DVBStreamerPreview = api;
})(typeof globalThis !== 'undefined' ? globalThis : this, function () {
  'use strict';

  function chooseHttpSource(payload) {
    var sources = Array.isArray(payload) ? payload : payload && payload.sources;
    if (!Array.isArray(sources)) throw Error('Ответ preview API должен содержать массив sources');
    var source = sources.find(function (s) {
      return s && String(s.kind || s.type || '').toLowerCase() === 'http' &&
        String(s.preview_kind || s.previewKind || '').toLowerCase() === 'mpegts' &&
        typeof (s.preview_url || s.previewUrl) === 'string' &&
        Boolean((s.preview_url || s.previewUrl).trim());
    });
    if (!source) return null;
    return {
      label: String(source.label || 'HTTP MPEG-TS'),
      url: (source.preview_url || source.previewUrl).trim()
    };
  }

  function chooseHlsSource(payload) {
    var sources = Array.isArray(payload) ? payload : payload && payload.sources;
    if (!Array.isArray(sources)) return null;
    var source = sources.find(function (s) {
      return s && String(s.kind || s.type || '').toLowerCase() === 'hls' &&
        String(s.preview_kind || s.previewKind || '').toLowerCase() === 'hls' &&
        typeof (s.preview_url || s.previewUrl) === 'string' &&
        Boolean((s.preview_url || s.previewUrl).trim());
    });
    return source ? {label: String(source.label || 'HLS'), url: source.preview_url.trim()} : null;
  }

  function safeBrowserUrl(raw, base, allowCrossOrigin) {
    if (!raw) return null;
    var url;
    try { url = new URL(raw, base); }
    catch (_) { throw Error('Некорректный адрес HTTP-предпросмотра'); }
    if (url.protocol !== 'http:' && url.protocol !== 'https:') {
      throw Error('Адрес предпросмотра должен быть HTTP(S)');
    }
    if (!allowCrossOrigin && url.origin !== new URL(base).origin) {
      throw Error('Предпросмотр должен выдаваться веб-сервером DVBStreamer (same-origin)');
    }
    return url.href;
  }

  function newSessionToken() {
    if (!window.crypto || typeof window.crypto.getRandomValues !== 'function') {
      throw Error('Браузер не поддерживает безопасный токен HTTP-предпросмотра');
    }
    var bytes = new Uint8Array(16);
    window.crypto.getRandomValues(bytes);
    return Array.from(bytes, function (value) {
      return value.toString(16).padStart(2, '0');
    }).join('');
  }

  function endServerSession(session) {
    if (!session) return;
    // keepalive lets the close request survive tab closing; network errors are
    // expected on navigation and cannot be handled by blocking the UI.
    try {
      var request = fetch('/api/streams/' + encodeURIComponent(session.id) + '/preview/close', {
        method: 'POST', credentials: 'same-origin', keepalive: true,
        headers: {'Content-Type': 'application/json'},
        body: JSON.stringify({session: session.token})
      });
      if (request && typeof request.catch === 'function') request.catch(function () {});
    } catch (_) {}
  }

  function element(tag, cls, content) {
    var node = document.createElement(tag);
    if (cls) node.className = cls;
    if (content != null) node.textContent = String(content);
    return node;
  }

  function install(options) {
    if (typeof document === 'undefined' || typeof window === 'undefined') {
      throw Error('install() запускается только в браузере');
    }
    options = options || {};
    var selector = options.tileSelector || '[data-stream-id]';
    var resolve = options.resolve || function (streamId, signal) {
      return fetch('/api/streams/' + encodeURIComponent(streamId) + '/preview', {
        credentials: 'same-origin', signal: signal, headers: {Accept: 'application/json'}
      }).then(function (response) {
        if (!response.ok) throw Error('Preview API: HTTP ' + response.status);
        return response.json();
      });
    };
    var activeTs = null, activeHls = null, activeRequest = null, requestSerial = 0;
    var activeSession = null;
    var modal = null, video = null, status = null, previousFocus = null;

    function message(text, error) {
      if (!status) return;
      status.textContent = text || '';
      status.className = 'tvp-status' + (error ? ' tvp-error' : '');
    }
    function resetMedia() {
      if (activeHls) {
        var oldHls = activeHls;
        activeHls = null;
        try { oldHls.destroy(); } catch (_) {}
      }
      if (activeTs) {
        var player = activeTs;
        activeTs = null;
        try { player.pause(); player.unload(); player.detachMediaElement(); player.destroy(); } catch (_) {}
      }
      if (video) {
        video.pause();
        video.removeAttribute('src');
        video.load();
      }
    }
    function close() {
      requestSerial++;
      if (activeRequest) { activeRequest.abort(); activeRequest = null; }
      var closing = activeSession;
      activeSession = null;
      // Closing one tile must never terminate another viewer's HTTP session.
      endServerSession(closing);
      resetMedia();
      if (modal) { modal.remove(); modal = null; }
      video = status = null;
      if (previousFocus && typeof previousFocus.focus === 'function') previousFocus.focus();
    }
    function playHls(source) {
      var url;
      try { url = safeBrowserUrl(source.url, window.location.href, options.allowCrossOrigin === true); }
      catch (error) { message(error.message, true); return; }
      try {
        video.muted = true;
        if (video.canPlayType('application/vnd.apple.mpegurl')) {
          video.src = url;
        } else if (window.Hls && typeof window.Hls.isSupported === 'function' &&
                   window.Hls.isSupported()) {
          var player = new window.Hls({
            enableWorker: false,
            lowLatencyMode: false,
            startLevel: -1,
            abrBandWidthFactor: 0.90,
            abrBandWidthUpFactor: 0.80,
            maxBufferLength: 20,
            maxMaxBufferLength: 30,
            backBufferLength: 30,
            liveSyncDurationCount: 3,
            liveMaxLatencyDurationCount: 6
          });
          activeHls = player;
          player.on(window.Hls.Events.ERROR, function (_event, data) {
            if (activeHls === player && data && data.fatal) {
              message('Ошибка HLS: ' + String(data.details || data.type || 'нет данных'), true);
            }
          });
          player.on(window.Hls.Events.LEVEL_SWITCHED, function (_event, data) {
            if (activeHls !== player || !data) return;
            var level = player.levels && player.levels[data.level];
            if (!level) return;
            var quality = level.height ? (level.height + 'p') :
              (level.width && level.height ? (level.width + 'x' + level.height) : ('уровень ' + data.level));
            var kbps = level.bitrate ? Math.round(level.bitrate / 1000) : 0;
            message('HLS · ' + source.label + ' · ' + quality +
              (kbps ? ' · ' + kbps + ' kbps' : '') + ' · Auto ABR');
          });
          player.attachMedia(video);
          player.loadSource(url);
        } else {
          message('Для HLS необходима поддержка браузера или локальная hls.js.', true);
          return;
        }
        message('HLS · ' + source.label + ' · звук включается в плеере');
        Promise.resolve(video.play()).catch(function () { message('Нажмите ▶ для запуска видео.'); });
      } catch (error) { resetMedia(); message('Ошибка HLS: ' + error.message, true); }
    }

    function playHttp(payload, streamId) {
      if (payload && payload.active === false) {
        message('Поток остановлен: временный HTTP-предпросмотр недоступен.', true);
        return;
      }
      var hls = chooseHlsSource(payload);
      // Input HLS may contain TS discontinuities that are handled by the
      // existing playlist; prefer it if a compatible browser player exists.
      var inputMode = String(payload && payload.input_mode || '').toLowerCase();
      var isHlsInput = (payload && payload.input_is_hls === true) || inputMode === 'hls';
      var canHls = (typeof video.canPlayType === 'function' &&
        video.canPlayType('application/vnd.apple.mpegurl')) ||
        (window.Hls && typeof window.Hls.isSupported === 'function' && window.Hls.isSupported());
      if (hls && canHls && isHlsInput) { playHls(hls); return; }
      var source = chooseHttpSource(payload);
      if (!source && hls && canHls) { playHls(hls); return; }
      if (!source) {
        message('Временный HTTP-предпросмотр недоступен для этого канала.', true);
        return;
      }
      var url;
      try {
        url = safeBrowserUrl(source.url, window.location.href, options.allowCrossOrigin === true);
        var previewPath = '/api/streams/' + encodeURIComponent(streamId) + '/preview.ts';
        var parsed = new URL(url);
        if (parsed.origin === window.location.origin && parsed.pathname === previewPath) {
          var token = newSessionToken();
          parsed.searchParams.set('session', token);
          url = parsed.href;
          activeSession = {id: streamId, token: token};
        }
      } catch (error) { message(error.message, true); return; }
      if (!window.mpegts || !window.mpegts.getFeatureList ||
          !window.mpegts.getFeatureList().mseLivePlayback) {
        message('Для HTTP MPEG-TS необходимы локальная mpegts.js и поддержка MediaSource.', true);
        return;
      }
      try {
        video.muted = true;
        var player = window.mpegts.createPlayer({type: 'mpegts', isLive: true, url: url},
          {enableWorker: false, lazyLoad: false, liveBufferLatencyChasing: false});
        activeTs = player;
        player.on(window.mpegts.Events.ERROR, function (_type, detail) {
          if (activeTs !== player) return;
          // If an already-configured HLS output exists (including satellite
          // channels), try its browser player before declaring preview failed.
          // No new source, encoder or public endpoint is created here.
          if (hls && canHls) {
            resetMedia();
            playHls(hls);
          } else {
            message('Ошибка HTTP MPEG-TS: ' + String(detail || 'нет данных') +
              '. Проверьте кодеки канала и доступность новых видеокадров.', true);
          }
        });
        player.attachMediaElement(video);
        player.load();
        message('HTTP MPEG-TS · ' + source.label +
          ' · приватный browser preview: H.264/AAC · звук включается в плеере.');
        Promise.resolve(player.play()).catch(function () {
          if (activeTs === player) message('Нажмите ▶ для запуска видео.');
        });
      } catch (error) {
        resetMedia();
        message('Ошибка HTTP MPEG-TS: ' + error.message, true);
      }
    }
    function open(streamId, streamName) {
      close();
      previousFocus = document.activeElement;
      var serial = requestSerial;
      modal = element('div', 'tvp-overlay');
      modal.setAttribute('role', 'presentation');
      var dialog = element('section', 'tvp-dialog');
      dialog.setAttribute('role', 'dialog');
      dialog.setAttribute('aria-modal', 'true');
      dialog.setAttribute('aria-label', 'HTTP-предпросмотр потока');
      var header = element('div', 'tvp-header');
      var title = element('h2', 'tvp-title', streamName || ('Поток ' + streamId));
      var closeBtn = element('button', 'tvp-close', '×');
      closeBtn.type = 'button';
      closeBtn.setAttribute('aria-label', 'Закрыть предпросмотр');
      closeBtn.addEventListener('click', close);
      header.append(title, closeBtn);
      video = element('video', 'tvp-video');
      video.controls = true;
      video.playsInline = true;
      video.preload = 'none';
      video.setAttribute('aria-label', 'HTTP-предпросмотр');
      // Report only actual browser video presentation, never connection,
      // CW, TS flags or a preliminary loadedmetadata event. Both HTTP
      // and HLS players reuse this same video element.
      var watchedVideo = video;
      var lastEvidence = 0;
      function reportPresentedFrame() {
        if (serial !== requestSerial || !modal || video !== watchedVideo ||
            watchedVideo.paused || watchedVideo.ended ||
            watchedVideo.videoWidth <= 0 || watchedVideo.readyState < 2) return;
        var now = Date.now();
        if (now - lastEvidence < 5000) return;
        lastEvidence = now;
        window.dispatchEvent(new CustomEvent('dvbstreamer5:preview-video-frame', {
          detail: {streamId: String(streamId)}
        }));
      }
      if (typeof watchedVideo.requestVideoFrameCallback === 'function') {
        function onPresentedFrame(_now, frame) {
          if (serial !== requestSerial || video !== watchedVideo || !modal) return;
          if (frame && frame.presentedFrames > 0) reportPresentedFrame();
          watchedVideo.requestVideoFrameCallback(onPresentedFrame);
        }
        watchedVideo.requestVideoFrameCallback(onPresentedFrame);
      } else {
        // Older browsers: advancing playback time with decoded video size.
        watchedVideo.addEventListener('timeupdate', function () {
          if (watchedVideo.currentTime > 0) reportPresentedFrame();
        });
      }
      status = element('div', 'tvp-status', 'Подключение к HTTP-потоку…');
      dialog.append(header, video, status);
      modal.append(dialog);
      modal.addEventListener('mousedown', function (event) { if (event.target === modal) close(); });
      document.body.append(modal);
      closeBtn.focus();
      activeRequest = new AbortController();
      Promise.resolve().then(function () { return resolve(streamId, activeRequest.signal); })
        .then(function (payload) {
          if (serial !== requestSerial || !modal) return;
          activeRequest = null;
          playHttp(payload, streamId);
        }).catch(function (error) {
          if (serial !== requestSerial || !modal || error.name === 'AbortError') return;
          activeRequest = null;
          message('Не удалось получить HTTP-предпросмотр: ' + error.message, true);
        });
    }
    function onDblClick(event) {
      if (event.target.closest('button, a, input, textarea, select, [contenteditable="true"]')) return;
      var tile = event.target.closest(selector);
      if (!tile || !tile.getAttribute('data-stream-id')) return;
      event.preventDefault();
      event.stopPropagation();
      open(tile.getAttribute('data-stream-id'),
        tile.getAttribute('data-stream-name') || tile.getAttribute('aria-label') || '');
    }
    function onKeyDown(event) { if (event.key === 'Escape' && modal) { event.preventDefault(); close(); } }
    document.addEventListener('dblclick', onDblClick, true);
    document.addEventListener('keydown', onKeyDown, true);
    // Handles tab navigation, not only the modal close button / Escape.
    window.addEventListener('pagehide', close);
    return {open: open, close: close, destroy: function () {
      close();
      document.removeEventListener('dblclick', onDblClick, true);
      document.removeEventListener('keydown', onKeyDown, true);
      window.removeEventListener('pagehide', close);
    }};
  }
  return {install: install, chooseHttpSource: chooseHttpSource,
    chooseHlsSource: chooseHlsSource, safeBrowserUrl: safeBrowserUrl};
});
// Register one delegated double-click handler. Tiles are rendered asynchronously.
window.dvbstreamerPreviewController = window.DVBStreamerPreview.install({
  tileSelector: '.tile[data-stream-id]'
});

// V10.8.320: schedule-driven burn-in ticker editor. Uses the dedicated
// metadata-only API: editing does not restart unrelated streams.
let tickerEditor = null;
// V332: discrete, repeatable motion speeds; keep older custom stored speeds
// intact until the operator explicitly chooses a new preset.
const tickerSpeedSteps = [5,8,10,12,15,18,20,24,30,36,40,45,50,60,75,90,120,150,200,300,450,600];
function tickerSetSpeed(value) {
  const select = document.getElementById('tickerSpeed');
  const slider = document.getElementById('tickerSpeedSlider');
  if (!select || !slider) return;
  const speed = Math.max(5,Math.min(600,Math.round(Number(value)||40)));
  select.querySelectorAll('option[data-custom-speed]').forEach(opt=>opt.remove());
  if (!tickerSpeedSteps.includes(speed)) {
    const option = document.createElement('option');
    option.dataset.customSpeed='1';
    option.value=String(speed);
    option.textContent=speed+' px/s ('+tickerWord('сохранено','saved','spremljeno')+')';
    select.append(option);
  }
  select.value=String(speed);
  let nearest=0;
  tickerSpeedSteps.forEach((step,i)=>{
    if (Math.abs(step-speed)<Math.abs(tickerSpeedSteps[nearest]-speed)) nearest=i;
  });
  slider.value=String(nearest);
}
function tickerEsc(value) {
  return String(value == null ? '' : value).replace(/&/g,'&amp;')
    .replace(/</g,'&lt;').replace(/>/g,'&gt;')
    .replace(/"/g,'&quot;').replace(/'/g,'&#39;');
}
function tickerWord(ru,en,hr) {
  return language==='ru'?ru:(language==='hr'?(hr||en):en);
}
function closeTickerModal() {
  var el=document.getElementById('tickerOverlayModal');
  if(el)el.remove();
  tickerEditor=null;
}

// V689.4: admin MMI controls. Never insert CAM-provided text as HTML.
function hardwareCiHexText(hex){
  if(typeof hex!=='string'||hex.length%2||!/^[0-9a-f]*$/i.test(hex))return '';
  let out='';for(let i=0;i<hex.length;i+=2){const n=parseInt(hex.slice(i,i+2),16);out+=n>=32&&n<=126?String.fromCharCode(n):'�';}
  return out;
}
function hardwareCiMmiPanel(root,d){
  const l=graphicsText;
  const make=(tag,text)=>{const e=document.createElement(tag);if(text)e.textContent=text;return e;};
  const label=make('label',l('CI-слот','CI slot','CI utor','CI-Schacht'));
  const slot=make('input');slot.type='number';slot.min='0';slot.max='31';slot.value='0';label.append(slot);root.append(label);
  const controls=make('div');root.append(controls);
  const status=make('p');status.setAttribute('role','status');root.append(status);
  const menu=make('div');root.append(menu);
  let snapshot=null,busy=false,timer=null,openingUntil=0;
  const request=(path,payload)=>fetchJson('/api/hardware-ci/mmi/'+path,{method:'POST',cache:'no-store',headers:{'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'},body:JSON.stringify(payload)},10000);
  const address=()=>{const n=Number(slot.value);if(!Number.isInteger(n)||n<0||n>31||slot.value==='')throw Error('Invalid slot');return {adapter:d.adapter,device:d.device,slot:n};};
  const button=(parent,text,fn)=>{const b=make('button',text);b.type='button';b.className='button-secondary';b.onclick=fn;parent.append(b);return b;};
  const refresh=async()=>{
    if(!root.isConnected){clearTimeout(timer);return;}
    if(busy)return;
    busy=true;clearTimeout(timer);slot.disabled=true;
    try{
      snapshot=await request('status',address());
      if(!root.isConnected)return;
      if(Date.now()>=openingUntil||!snapshot.worker_active||!snapshot.configured)openingUntil=0;
      if(openingUntil&&snapshot.mmi?.ready){
        openingUntil=0;
        await request('command',{...address(),revision:snapshot.mmi.revision,action:'enter'});
      }
      render();
    }
    catch(e){openingUntil=0;snapshot=null;menu.replaceChildren();status.textContent=e.message||String(e);renderButtons();}
    finally{busy=false;slot.disabled=false;if(root.isConnected)timer=setTimeout(refresh,3000);}
  };
  const send=async(action,choice)=>{
    if(busy||!root.isConnected||!snapshot?.configured)return;
    if(action==='enter'&&!snapshot.mmi?.ready){
      busy=true;clearTimeout(timer);slot.disabled=true;
      try{
        await request('command',{...address(),action:'prepare',revision:'0'});
        openingUntil=Date.now()+50000;
      }catch(e){status.textContent=e.message;timer=setTimeout(refresh,3000);return;}
      finally{busy=false;slot.disabled=false;}
      await refresh();return;
    }
    if(!snapshot.mmi?.ready)return;
    busy=true;clearTimeout(timer);slot.disabled=true;
    try{await request('command',{...address(),revision:snapshot.mmi.revision,action,...(choice===undefined?{}:{choice})});}
    catch(e){status.textContent=e.message||String(e);}
    finally{busy=false;slot.disabled=false;await refresh();}
  };
  const enter=button(controls,l('Меню CAM','CAM menu','CAM izbornik','CAM-Menü'),()=>send('enter'));
  const close=button(controls,l('Закрыть меню','Close menu','Zatvori izbornik','Menü schließen'),()=>send('close'));
  button(controls,l('Обновить','Refresh','Osvježi','Aktualisieren'),refresh);
  function renderButtons(){
    enter.disabled=!snapshot?.configured||!!openingUntil;
    close.disabled=!snapshot?.mmi?.ready;
  }
  function render(){
    renderButtons();menu.replaceChildren();
    const m=snapshot?.mmi,st=m?.state||{};
    status.textContent=!snapshot.configured?l('MMI отключён для слота','MMI disabled for this slot','MMI je isključen','MMI deaktiviert'):
      m?.ready?l('MMI готов','MMI ready','MMI spreman','MMI bereit')+' · '+m.request_result:
      snapshot.worker_active?l('Подключение CAM','Connecting CAM','Spajanje CAM-a','CAM wird verbunden'):
      snapshot.recovery_state==='failed'?l('Ошибка CAM','CAM failed','Greška CAM-a','CAM-Fehler'):
      l('Для подключения нажмите «Меню CAM»','Select CAM menu to connect','Odaberite CAM izbornik','CAM-Menü zum Verbinden wählen');
    const info=snapshot.cam_information;
    const hex=n=>'0x'+Number(n).toString(16).toUpperCase().padStart(4,'0');
    if(info?.application_received)menu.append(make('p',hardwareCiHexText(info.menu_text_hex)+' · '+
      l('Производитель','Manufacturer','Proizvođač','Hersteller')+' '+hex(info.manufacturer_id)+' / '+hex(info.manufacturer_code)));
    if(info?.caids?.length)menu.append(make('p','CAID '+info.caids.map(hex).join(', ')));
    if(Number.isInteger(snapshot?.waiting_clients)){
      menu.append(make('p',l('Программы CAM','CAM services','CAM servisi','CAM-Programme')+': '+Number(snapshot.reserved_services||0)+' / '+Number(snapshot.service_limit||0)+' · '+l('В очереди','Waiting','Na čekanju','Wartend')+': '+snapshot.waiting_clients));
      menu.append(make('p',l('Резерв высокого приоритета','High priority reserve','Rezerva visokog prioriteta','Reserve hoher Priorität')+': '+Number(snapshot.priority_reserve||0)+' · '+l('Автомаршрут','Auto route','Automatska ruta','Auto-Route')+': '+(snapshot.route_allowed?'✓':'—')));
      for(const service of (Array.isArray(snapshot.services)?snapshot.services:[]))menu.append(make('p','SID '+Number(service.sid)+' · '+l('Потребители','Consumers','Korisnici','Verbraucher')+': '+Number(service.consumers)));
      if(snapshot.recovery_state)menu.append(make('p',l('Восстановление','Recovery','Oporavak','Wiederherstellung')+': '+String(snapshot.recovery_state)+' · '+Number(snapshot.recovery_cycles||0)+' / 3 · '+l('Попытки','Attempts','Pokušaji','Versuche')+': '+Number(snapshot.reconnect_attempts||0)));
      if(snapshot.link_outage){const o=snapshot.link_outage;menu.append(make('p',l('Прерывание готовности CAM','CAM readiness interruption','Prekid spremnosti CAM-a','CAM-Bereitschaftsausfall')+': '+Number(o.active?o.current_ms:o.last_ms)+' ms · '+l('Максимум','Maximum','Maksimum','Maximum')+' '+Number(o.max_ms||0)+' ms'));}
      if(snapshot.last_link_failure&&snapshot.last_link_failure!=='none')menu.append(make('p',l('Последняя ошибка CI','Last CI failure','Zadnja CI greška','Letzter CI-Fehler')+': '+String(snapshot.last_link_failure)+' · '+String(snapshot.last_link_error||'')));
      if(snapshot.last_admission_error)menu.append(make('p',String(snapshot.last_admission_error)));
      for(const q of (Array.isArray(snapshot.wait_queue)?snapshot.wait_queue:[])){
        menu.append(make('p','SID '+Number(q.sid)+' · '+l('Приоритет','Priority','Prioritet','Priorität')+' '+Number(q.priority)+' → '+Number(q.effective_priority)+' · '+Math.ceil(Number(q.remaining_ms||0)/1000)+' s'));
      }
    }
    if(st.menu_pending){
      for(const field of ['title_hex','subtitle_hex'])menu.append(make('p',hardwareCiHexText(st[field])));
      (Array.isArray(st.choices_hex)?st.choices_hex:[]).forEach((value,i)=>{
        const text=hardwareCiHexText(value);if(st.list)menu.append(make('p',text));else button(menu,(i+1)+'. '+text,()=>send('choose',i+1));
      });
      menu.append(make('p',hardwareCiHexText(st.bottom_hex)));
    }
    if(st.prompt_pending){
      menu.append(make('p',hardwareCiHexText(st.prompt_hex)));
      menu.append(make('p',l('Ввод PIN пока отключён','PIN entry not enabled yet','Unos PIN-a još nije omogućen','PIN-Eingabe noch deaktiviert')));
      button(menu,l('Отменить запрос','Cancel request','Otkaži zahtjev','Anfrage abbrechen'),()=>send('cancel'));
    }
  }
  slot.onchange=()=>{openingUntil=0;snapshot=null;menu.replaceChildren();renderButtons();refresh();};
  renderButtons();refresh();
}
async function hardwareCiAllocationSummary(root){
  const l=graphicsText;try{
    const data=await fetchJson('/api/hardware-ci/allocation/status',{method:'POST',cache:'no-store',headers:{'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'},body:'{}'},10000);
    if(!root.isConnected)return;
    const workers=Array.isArray(data.active_workers)?data.active_workers:[];
    root.replaceChildren();
    for(const w of workers){const p=document.createElement('p');p.textContent='CA '+Number(w.adapter)+':'+Number(w.device)+':'+Number(w.slot)+' · '+Number(w.reserved_services)+' / '+Number(w.service_limit)+' · '+l('Резерв','Reserve','Rezerva','Reserve')+' '+Number(w.priority_reserve)+' · '+l('Очередь','Queue','Red','Warteschlange')+' '+Number(w.waiting_clients);root.append(p);}
    if(!workers.length)root.textContent=l('Нет активных CAM','No active CAM','Nema aktivnih CAM-ova','Keine aktiven CAMs');
  }catch(e){if(root.isConnected)root.textContent=e.message||String(e);}
}
async function hardwareCiMonitoring(root){
  const l=graphicsText;
  const make=(tag,label)=>{const el=document.createElement(tag);if(label)el.textContent=label;return el;};
  root.replaceChildren();
  root.append(make('h3',l('Мониторинг CAM','CAM monitoring','Nadzor CAM-a','CAM-Überwachung')));
  const controls=make('div'),content=make('div');root.append(controls,content);
  const refresh=make('button',l('Обновить','Refresh','Osvježi','Aktualisieren'));refresh.type='button';controls.append(refresh);
  const download=make('button',l('Экспорт JSON','Export JSON','Izvoz JSON','JSON exportieren'));download.type='button';download.disabled=true;controls.append(download);
  let snapshot=null;
  download.onclick=()=>{if(!snapshot)return;const url=URL.createObjectURL(new Blob([JSON.stringify(snapshot,null,2)],{type:'application/json'}));const a=make('a');a.href=url;a.download='hardware-ci-monitoring.json';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);};
  async function load(){
    if(!root.isConnected)return;refresh.disabled=true;
    try{
      const data=await fetchJson('/api/hardware-ci/monitoring',{method:'POST',cache:'no-store',headers:{'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'},body:'{}'},10000);
      if(!root.isConnected)return;snapshot=data;download.disabled=false;content.replaceChildren();
      content.append(make('p',l('История текущего CAM Worker, до 120 точек и 64 событий.','Current CAM worker history, up to 120 samples and 64 events.','Povijest trenutnog CAM procesa, do 120 uzoraka i 64 događaja.','Historie des aktuellen CAM-Workers, bis 120 Messpunkte und 64 Ereignisse.')));
      for(const s of (data.slots||[])){
        const card=make('div');card.className='edit-section';content.append(card);
        card.append(make('strong','CA '+s.adapter+':'+s.device+':'+s.slot+' · '+s.state+' · '+s.used+'/'+s.limit));
        const h=s.history||{};card.append(make('p',l('Готовность за время наблюдения','Observed readiness','Promatrana spremnost','Beobachtete Bereitschaft')+': '+(h.readiness_percent==null?'—':Number(h.readiness_percent).toFixed(2)+'%')));
        const chart=make('div');chart.style.cssText='display:flex;align-items:flex-end;gap:1px;height:48px;';chart.setAttribute('role','img');chart.setAttribute('aria-label',l('История загрузки CAM','CAM load history','Povijest opterećenja CAM-a','CAM-Auslastungsverlauf'));
        for(const p of (h.samples||[])){const bar=make('span');bar.style.cssText='flex:1;min-width:1px;height:'+Math.max(3,Math.min(100,100*Number(p.used)/Math.max(1,Number(p.limit))))+'%;background:'+(p.ready?'#64748b':'#d97706');bar.title=p.used+'/'+p.limit+' · '+(p.ready?'ready':'not ready');chart.append(bar);}
        card.append(chart);
        for(const c of (s.consumers||[])){const o=c.recovery_outage||{};card.append(make('p','SID '+c.sid+' · '+c.status+' · clear='+c.clear_packets+' / scrambled='+c.scrambled_packets+' · '+Number(o.active?o.current_ms:o.last_ms||0)+' ms'));}
        const details=make('details');details.append(make('summary',l('История событий','Event history','Povijest događaja','Ereignisverlauf')));
        for(const e of (h.events||[]).slice().reverse())details.append(make('p','+'+e.at_monotonic_ms+' ms · '+e.state+' · '+e.reason));card.append(details);
      }
      const incidents=data.incidents||{};
      for(const row of [...(incidents.active||[]),...(incidents.completed||[]).slice(-20).reverse()]){
        content.append(make('p','CA '+row.slot+' · '+row.status+' · '+row.duration_s+' s · SID '+(row.sids||[]).join(', ')));
      }
    }catch(e){if(root.isConnected){snapshot=null;download.disabled=true;content.textContent=e.message||String(e);}}
    finally{refresh.disabled=false;}
  }
  refresh.onclick=()=>{if(!refresh.disabled)load();};await load();
  const timer=setInterval(()=>{if(!root.isConnected){clearInterval(timer);return;}if(!refresh.disabled)load();},5000);
}
async function hardwareCiArchivePanel(root){
  const l=graphicsText,make=(tag,text)=>{const e=document.createElement(tag);if(text)e.textContent=text;return e;};
  root.append(make('h3',l('Долговременная история CAM','CAM historical archive','Arhiva CAM-a','CAM-Archiv')));
  const select=make('select');for(const [v,t] of [[24,'24 h'],[168,'7 d'],[720,'30 d']]){const o=make('option',t);o.value=String(v);select.append(o);}root.append(select);
  const output=make('div');root.append(output);
  let snapshot=null;
  const save=(data,type,name)=>{const url=URL.createObjectURL(new Blob([data],{type}));const a=make('a');a.href=url;a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);};
  const json=make('button','JSON'),csv=make('button','CSV');json.type=csv.type='button';root.append(json,csv);
  json.onclick=()=>{if(snapshot)save(JSON.stringify(snapshot,null,2),'application/json','cam-history.json');};
  csv.onclick=()=>{if(snapshot){const rows=['slot,hour_utc,observed_s,ready_s'];for(const b of snapshot.buckets||[])rows.push([String(b.slot).replace(/[^0-9:]/g,''),new Date(Number(b.hour)*1000).toISOString(),Number(b.observed_s),Number(b.ready_s)].join(','));save(rows.join('\n'),'text/csv','cam-history.csv');}};
  async function load(){snapshot=null;json.disabled=csv.disabled=true;select.disabled=true;try{
    const d=await fetchJson('/api/hardware-ci/history',{method:'POST',cache:'no-store',headers:{'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'},body:JSON.stringify({hours:Number(select.value)})},10000);
    if(!root.isConnected)return;snapshot=d;output.replaceChildren();json.disabled=csv.disabled=false;
    output.append(make('p',l('Почасовые данные, только наблюдаемое время','Hourly data, observed time only','Satni podaci, samo promatrano vrijeme','Stundendaten, nur beobachtete Zeit')));
    if(d.storage_error)output.append(make('p',d.storage_error));
    for(const s of d.summary||[])output.append(make('p','CA '+s.slot+' · '+Number(s.readiness_percent).toFixed(2)+'% · '+Number(s.observed_s)+' s · MTTR '+(s.mttr_s==null?'—':Number(s.mttr_s).toFixed(1)+' s')+' · '+l('Готовое время / инцидент','Ready time / incident','Spremno vrijeme / incident','Bereitschaftszeit / Vorfall')+' '+(s.observed_ready_seconds_per_completed_incident==null?'—':Number(s.observed_ready_seconds_per_completed_incident).toFixed(1)+' s')));
    const events=make('details');events.append(make('summary',l('Журнал событий','Event log','Dnevnik događaja','Ereignisprotokoll')));
    for(const e of (d.events||[]).slice(-200).reverse())events.append(make('p',new Date(Number(e.at)*1000).toISOString()+' · '+e.slot+' · '+e.state));output.append(events);
  }catch(e){if(root.isConnected)output.textContent=e.message||String(e);}finally{select.disabled=false;}}
  select.onchange=load;await load();
}
async function hardwareCiSlotPolicyEditor(root){
  const l=graphicsText;
  const make=(tag,label)=>{const el=document.createElement(tag);if(label)el.textContent=label;return el;};
  const call=(payload)=>fetchJson('/api/hardware-ci/slot-policy',{method:'POST',cache:'no-store',headers:{'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'},body:JSON.stringify(payload)},10000);
  try{
    let snapshot=await call({action:'read'});if(!root.isConnected)return;
    const original=JSON.stringify(snapshot.entries);
    root.replaceChildren();
    root.append(make('h3',l('Настройки физических CI-слотов','Physical CI slot settings','Postavke fizičkih CI utora','Physische CI-Schächte')));
    root.append(make('p',l('Сохранение не перезапускает службу. Параметры вступают в силу после планового перезапуска. Разрешайте автомаршрут только после проверки TS.','Saving does not restart the service. Changes take effect after a planned restart. Allow auto routing only after TS verification.','Spremanje ne pokreće servis ponovno. Promjene vrijede nakon planiranog ponovnog pokretanja. Dopustite rutu tek nakon TS provjere.','Speichern startet den Dienst nicht neu. Änderungen gelten nach geplantem Neustart. Auto-Route erst nach TS-Prüfung erlauben.')));
    const status=make('p');status.setAttribute('role','status');root.append(status);
    const rows=make('div');root.append(rows);
    function addRow(value){
      const row=make('div');row.className='edit-section';rows.append(row);
      const fields=[['adapter','Adapter',0,255],['device','CA',0,255],['slot','Slot',0,31],['limit',l('Лимит','Limit','Limit','Limit'),1,16],['reserve',l('Резерв','Reserve','Rezerva','Reserve'),0,16]];
      for(const [key,title,min,max] of fields){const label=make('label',title);const input=make('input');input.type='number';input.min=String(min);input.max=String(max);input.step='1';input.value=String(value[key]);input.dataset.key=key;label.append(input);row.append(label);}
      for(const [key,title] of [['route_allowed',l('Автомаршрут','Auto route','Automatska ruta','Auto-Route')],['mmi_enabled','MMI']]){const label=make('label',title);const input=make('input');input.type='checkbox';input.checked=value[key]===true;input.dataset.key=key;label.append(input);row.append(label);}
      const remove=make('button',l('Удалить','Remove','Ukloni','Entfernen'));remove.type='button';remove.onclick=()=>row.remove();row.append(remove);
    }
    for(const row of snapshot.entries||[])addRow(row);
    const add=make('button',l('Добавить слот','Add slot','Dodaj utor','Schacht hinzufügen'));add.type='button';add.onclick=()=>{if(rows.children.length<128)addRow({adapter:0,device:0,slot:0,limit:1,reserve:0,route_allowed:false,mmi_enabled:false});};root.append(add);
    const save=make('button',l('Сохранить для следующего запуска','Save for next startup','Spremi za sljedeće pokretanje','Für nächsten Start speichern'));save.type='button';root.append(save);
    status.textContent=snapshot.restart_required?l('Требуется плановый перезапуск','Planned restart required','Potreban planirani restart','Geplanter Neustart nötig'):'';
    save.onclick=async()=>{
      const entries=Array.from(rows.children,row=>{const v={};for(const input of row.querySelectorAll('input[data-key]'))v[input.dataset.key]=input.type==='checkbox'?input.checked:(input.value===''?null:Number(input.value));return v;});
      if(entries.some(v=>['adapter','device','slot','limit','reserve'].some(k=>!Number.isInteger(v[k])))){status.textContent=l('Проверьте числовые поля','Check numeric fields','Provjerite brojeve','Zahlen prüfen');return;}
      if(!confirm(l('Сохранить настройки для следующего запуска службы?','Save settings for the next service startup?','Spremiti postavke za sljedeće pokretanje?','Einstellungen für nächsten Dienststart speichern?')))return;
      save.disabled=true;
      try{await call({action:'save',entries,expected:JSON.parse(original),maintenance_confirmed:true});if(root.isConnected)await hardwareCiSlotPolicyEditor(root);}
      catch(e){status.textContent=e.message||String(e);}
      finally{save.disabled=false;}
    };
  }catch(e){if(root.isConnected)root.textContent=e.message||String(e);}
}
async function hardwareCiCompatibilityPanel(root){
  const l=graphicsText,make=(tag,text)=>{const e=document.createElement(tag);if(text)e.textContent=text;return e;};
  root.replaceChildren();
  root.append(make('h3',l('Совместимость CI / CI+','CI / CI+ compatibility','Kompatibilnost CI / CI+','CI / CI+ Kompatibilität')));
  root.append(make('p',l('CI+ не реализован. Отчёт пассивный: объявленные ресурсы не подтверждают аутентификацию или защищённый маршрут TS.','CI+ is not implemented. Passive report: announced resources do not verify authentication or a protected TS path.','CI+ nije implementiran. Pasivno izvješće ne potvrđuje autentikaciju ni zaštićeni TS put.','CI+ ist nicht implementiert. Passiver Bericht bestätigt weder Authentifizierung noch geschützten TS-Pfad.')));
  const content=make('div'),refresh=make('button',l('Обновить отчёт','Refresh report','Osvježi izvješće','Bericht aktualisieren')),download=make('button',l('Экспорт JSON','Export JSON','Izvoz JSON','JSON exportieren'));
  refresh.type=download.type='button';download.disabled=true;root.append(refresh,download,content);let report=null;
  const hex=id=>'0x'+Number(id).toString(16).padStart(8,'0').toUpperCase();
  download.onclick=()=>{if(!report)return;const url=URL.createObjectURL(new Blob([JSON.stringify(report,null,2)],{type:'application/json'}));const a=make('a');a.href=url;a.download='hardware-ci-compatibility.json';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);};
  async function load(){
    refresh.disabled=true;download.disabled=true;try{
      const data=await fetchJson('/api/hardware-ci/compatibility',{method:'POST',cache:'no-store',headers:{'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'},body:'{}'},10000);
      if(!root.isConnected)return;report=data;content.replaceChildren();download.disabled=false;
      for(const d of data.devices||[])content.append(make('p',String(d.path)+' · '+String(d.diagnostics?.driver||'—')+' · '+String(d.diagnostics?.kernel_release||'—')));
      for(const s of data.active_slot_profiles||[]){
        const section=make('div');section.className='edit-section';content.append(section);
        section.append(make('strong','CA '+s.adapter+':'+s.device+':'+s.slot+' · '+s.assessment));
        section.append(make('p',l('Ресурсы CAM','CAM resources','CAM resursi','CAM-Ressourcen')+': '+(s.module_resources||[]).map(hex).join(', ')));
        section.append(make('p',l('Ресурсы хоста','Host resources','Resursi hosta','Host-Ressourcen')+': '+(s.host_resources||[]).map(hex).join(', ')));
        section.append(make('p',l('Нереализованные ресурсы','Unimplemented resources','Neimplementirani resursi','Nicht implementierte Ressourcen')+': '+(s.unimplemented_module_resources||[]).map(hex).join(', ')));
      }
    }catch(e){if(root.isConnected){report=null;content.textContent=e.message||String(e);}}finally{refresh.disabled=false;}
  }
  refresh.onclick=load;await load();
}
async function openHardwareCiModal(){
  window.hardwareCiReauthPending = false;
  const l=graphicsText,esc=escapeHtmlValue;
  try{
    const data=await fetchJson('/api/hardware-ci',{cache:'no-store'},10000);
    const list=Array.isArray(data.devices)?data.devices:[];
    openModal('<h2>'+l('Аппаратные CI / CAM','Hardware CI / CAM','Hardverski CI / CAM','Hardware CI / CAM')+'</h2><div id="hardwareCiAllocationSummary"></div><div class="edit-section" id="hardwareCiSlotPolicy"></div><div class="edit-section" id="hardwareCiMonitoring"></div><div class="edit-section" id="hardwareCiArchive"></div><div class="edit-section" id="hardwareCiCompatibility"></div>'+
      '<p class="field-help">'+l('Обнаружение устройств не открывает CI. Экспериментальное управление CAM настраивается в плитке канала. Проверку выполняйте только при свободном CA-устройстве.','Inventory does not open CI devices. Experimental CAM control is configured per tile. Probe only an idle CA device.','Popis ne otvara CI uređaje. Eksperimentalni CAM konfigurira se po kanalu. Provjerite samo slobodan CA uređaj.','Die Inventur öffnet keine CI-Geräte. Experimentelle CAM-Steuerung pro Kanal. Nur freie CA-Geräte prüfen.')+'</p>'+
      (list.length?list.map((d,i)=>'<div class="edit-section"><strong>'+esc(d.path)+'</strong> <button type="button" class="button-secondary" id="hardwareCiProbe'+i+'">'+l('Проверить слоты','Probe slots','Provjeri utore','Schächte prüfen')+'</button><pre id="hardwareCiResult'+i+'" style="white-space:pre-wrap;font-size:11px"></pre></div>').join(''):'<p>'+l('Устройства CA не обнаружены. Проверьте драйвер и /dev/dvb.','No CA devices detected. Check driver and /dev/dvb.','CA uređaji nisu pronađeni. Provjerite upravljački program i /dev/dvb.','Keine CA-Geräte gefunden. Treiber und /dev/dvb prüfen.')+'</p>')+
      '<div class="modal-actions"><button class="button-secondary" onclick="closeModal()">'+t('cancel')+'</button><button class="button-secondary" onclick="openHardwareCiModal()">'+l('Обновить','Refresh','Osvježi','Aktualisieren')+'</button></div>');
    const summary=document.getElementById('hardwareCiAllocationSummary');if(summary)hardwareCiAllocationSummary(summary);
    const policy=document.getElementById('hardwareCiSlotPolicy');if(policy)hardwareCiSlotPolicyEditor(policy);
    const monitoring=document.getElementById('hardwareCiMonitoring');if(monitoring)hardwareCiMonitoring(monitoring);
    const archive=document.getElementById('hardwareCiArchive');if(archive)hardwareCiArchivePanel(archive);
    const compatibility=document.getElementById('hardwareCiCompatibility');if(compatibility)hardwareCiCompatibilityPanel(compatibility);
    list.forEach((d,i)=>{
      const button=document.getElementById('hardwareCiProbe'+i),out=document.getElementById('hardwareCiResult'+i);
      const panel=document.createElement('div');panel.className='edit-section';out.after(panel);hardwareCiMmiPanel(panel,d);
      button.onclick=async()=>{
        if(!confirm(l('Проверка открывает CA-устройство. Выполнять только когда CAM не используется и запланировано обслуживание. Продолжить?','Probe opens the CA device. Only run during maintenance when no other application uses the CAM. Continue?','Provjera otvara CA uređaj. Pokrenite samo tijekom održavanja kada CAM nije u uporabi. Nastaviti?','Die Prüfung öffnet das CA-Gerät. Nur bei Wartung ohne andere CAM-Nutzung ausführen. Fortfahren?')))return;
        button.disabled=true;try{
          const v=await fetchJson('/api/hardware-ci/probe',{method:'POST',headers:{'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'},body:JSON.stringify({adapter:d.adapter,device:d.device,maintenance_confirmed:true})},15000);
          const details=document.createElement('details'),summary=document.createElement('summary');
          summary.textContent=l('Диагностика слота','Slot diagnostics','Dijagnostika utora','Slotdiagnose');
          details.append(summary,document.createTextNode(JSON.stringify(v,null,2)));
          const rows=(v.slots||[]).map(x=>{
            const state=x.status!=='ok'?l('Ошибка чтения','Read error','Greška čitanja','Lesefehler'):
              !x.present?l('Нет модуля','Empty','Prazno','Leer'):
              x.ready?l('Готов','Ready','Spreman','Bereit'):l('Инициализация','Initializing','Pokretanje','Initialisierung');
            return l('Слот','Slot','Utor','Schacht')+' '+x.slot+' · '+state;
          });
          out.replaceChildren(document.createTextNode(rows.join('\n')||String(v.error||v.status||'—')),details);
        }catch(e){out.textContent=e.message||String(e);}finally{button.disabled=false;}
      };
    });
  }catch(e){nativeUiAlert(e.message||String(e));}
}

let graphicsEditor=null;
function graphicsText(ru,en,hr,de){return ({ru,en,hr,de})[language]||en;}
function graphicsDefault(id){
  return {stream_id:id,logo_enabled:false,remove_enabled:false,opacity:100,
    logo_rect:{x:82,y:3,w:15,h:10},remove_rect:{x:82,y:3,w:15,h:10},
    width:0,height:0,frames:[]};
}
function graphicsRectFields(prefix,rect){
  const labels={x:'X %',y:'Y %',w:graphicsText('Ширина %','Width %','Širina %','Breite %'),
    h:graphicsText('Высота %','Height %','Visina %','Höhe %')};
  return Object.keys(labels).map(k=>'<label>'+labels[k]+'<input type="number" id="'+prefix+k+
    '" min="'+(k==='x'||k==='y'?0:1)+'" max="'+(k==='x'||k==='y'?99:50)+'" step="1" value="'+rect[k]+'"></label>').join('');
}
async function openGraphicsModal(mode='static'){
  const l=graphicsText;
  try{
    const data=await fetchJson('/api/graphics',{cache:'no-store'},10000);
    if(!data.streams?.length){nativeUiAlert(l('Нет подходящих каналов с видеотранскодированием.','No eligible video transcoding channels.','Nema prikladnih kanala s video transkodiranjem.','Keine geeigneten Kanäle mit Videotranscodierung.'));return;}
    graphicsEditor={data,mode,id:data.streams[0].id,entry:null,busy:false};
    graphicsRender();
  }catch(e){nativeUiAlert(e.message||String(e));}
}
function graphicsRender(){
  const g=graphicsEditor,l=graphicsText;
  if(!g)return;
  g.entry=JSON.parse(JSON.stringify(g.data.entries.find(e=>e.stream_id===g.id)||graphicsDefault(g.id)));
  g.selected=g.mode==='remove'?'R':'L';g.drag=null;
  const e=g.entry,esc=escapeHtmlValue;
  const fields=(p,r)=>'<div class="graphics-region-fields">'+graphicsRectFields(p,r)+'</div>';
  const logo=l('Новый логотип','New logo','Novi logotip','Neues Logo');
  const remove=l('Удаляемая область','Removal region','Područje uklanjanja','Entfernungsbereich');
  openModal('<h2>'+l('Графика вещания','Broadcast graphics','Grafika emitiranja','Sendegrafik')+'</h2>'+
    '<div class="graphics-top"><label for="graphicsStream">'+l('Канал','Channel','Kanal','Kanal')+'</label><select id="graphicsStream">'+
    g.data.streams.map(s=>'<option value="'+esc(s.id)+'" '+(s.id===g.id?'selected':'')+'>'+esc(s.name||s.id)+'</option>').join('')+'</select></div>'+
    '<div class="graphics-layout"><div><div class="graphics-preview-tools">'+
    '<button type="button" class="button-secondary" id="graphicsSelectL" aria-pressed="false">'+logo+'</button>'+
    '<button type="button" class="button-secondary" id="graphicsSelectR" aria-pressed="false">'+remove+'</button></div>'+
    '<canvas id="graphicsPreview" width="640" height="360"></canvas>'+
    '<small class="graphics-note">'+l('Выберите область. Перетащите её мышью; тяните за углы для изменения размера. Синий — логотип, красный — маска. Это схема, не живое видео.','Select a region. Drag to move; drag the corners to resize. Blue: logo, red: mask. Layout preview, not live video.','Odaberite područje. Povucite za pomicanje, kutove za promjenu veličine. Plavo: logo, crveno: maska. Shema, ne video uživo.','Bereich auswählen. Ziehen zum Verschieben, Ecken zum Skalieren. Blau: Logo, rot: Maske. Schema, kein Livevideo.')+'</small>'+
    '<small class="graphics-note">'+l('Координаты и размер — в процентах кадра.','Position and size are percentages of the frame.','Položaj i veličina su postoci kadra.','Position und Größe in Bildprozent.')+'</small></div>'+
    '<div class="graphics-options"><details class="edit-section" id="graphicsLogoPanel" '+(g.mode!=='remove'?'open':'')+'><summary>'+logo+'</summary>'+
    '<label class="checkbox-inline"><input id="graphicsLogo" type="checkbox" '+(e.logo_enabled?'checked':'')+'>'+l('Включить логотип','Enable logo','Uključi logotip','Logo aktivieren')+'</label>'+
    '<label>'+l('Загрузить PNG / JPEG / GIF или кадры PNG','Upload PNG / JPEG / GIF or PNG frames','Učitaj PNG / JPEG / GIF ili PNG kadrove','PNG / JPEG / GIF oder PNG-Bilder laden')+
    '<input id="graphicsFiles" type="file" multiple accept="image/png,image/jpeg,image/gif,.png,.jpg,.jpeg,.gif"></label>'+
    '<div id="graphicsFileStatus" class="graphics-note"></div>'+
    '<label>'+l('Интервал PNG-кадров, мс','PNG frame duration, ms','Trajanje PNG kadra, ms','PNG-Bilddauer, ms')+'<input id="graphicsFrameMs" type="number" min="20" max="10000" value="100"></label>'+
    fields('graphicsL',e.logo_rect)+
    '<label>'+l('Непрозрачность %','Opacity %','Neprozirnost %','Deckkraft %')+'<input id="graphicsOpacity" type="number" min="0" max="100" value="'+e.opacity+'"></label>'+
    '<button type="button" class="button-secondary" id="graphicsClear">'+l('Удалить файл','Clear logo file','Ukloni datoteku','Datei löschen')+'</button></details>'+
    '<details class="edit-section" id="graphicsRemovePanel" '+(g.mode==='remove'?'open':'')+'><summary>'+remove+'</summary>'+
    '<label class="checkbox-inline"><input id="graphicsRemove" type="checkbox" '+(e.remove_enabled?'checked':'')+'>'+l('Включить маску','Enable mask','Uključi masku','Maske aktivieren')+'</label>'+
    fields('graphicsR',e.remove_rect)+'<small>'+l('Маскировка по краям; скрытые детали не восстанавливаются.','Edge interpolation; hidden detail is not recovered.','Interpolacija rubova; skriveni detalji se ne obnavljaju.','Randinterpolation; verdeckte Details werden nicht rekonstruiert.')+'</small></details>'+
    '<small class="graphics-note">'+l('GIF: серверный импорт по HTTP/HTTPS, до 4 МиБ и 60 кадров; до 512 КиБ RGBA после масштабирования.','GIF: server import over HTTP/HTTPS, up to 4 MiB and 60 frames; 512 KiB RGBA after scaling.','GIF: uvoz na poslužitelju preko HTTP/HTTPS, do 4 MiB i 60 kadrova; 512 KiB RGBA nakon skaliranja.','GIF: Serverimport per HTTP/HTTPS, bis 4 MiB und 60 Bilder; 512 KiB RGBA nach Skalierung.')+'</small></div></div>'+
    '<small class="graphics-note">'+l('Требуется видеотранскодирование. При zero-copy возможна короткая пауза или необходимость перезапустить канал.','Video transcoding required. Zero-copy may briefly pause or require a channel restart.','Potrebno video transkodiranje. Zero-copy može kratko zastati ili tražiti ponovno pokretanje kanala.','Videotranscodierung nötig. Zero-Copy kann kurz pausieren oder einen Kanalneustart erfordern.')+'</small>'+
    '<div class="modal-actions"><button class="button-secondary" onclick="closeModal()">'+t('cancel')+'</button><button class="button-primary" id="graphicsSave">'+t('save')+'</button></div><div id="graphicsStatus" aria-live="polite"></div>');
  document.getElementById('modalContent').classList.add('graphics-modal');
  const el=id=>document.getElementById(id);
  el('graphicsStream').onchange=()=>{if(!g.busy){g.id=el('graphicsStream').value;graphicsRender();}};
  for(const id of ['graphicsRemove','graphicsLogo','graphicsOpacity',...['graphicsR','graphicsL'].flatMap(p=>['x','y','w','h'].map(k=>p+k))])
    el(id).addEventListener('input',graphicsPreview);
  for(const k of ['L','R']){
    el('graphicsSelect'+k).onclick=()=>graphicsSelectRegion(k);
    for(const q of ['x','y','w','h'])el('graphics'+k+q).addEventListener('change',()=>graphicsWriteRect('graphics'+k,graphicsReadRect('graphics'+k)));
  }
  el('graphicsFiles').onchange=()=>graphicsImport(Array.from(el('graphicsFiles').files||[]));
  el('graphicsClear').onclick=()=>{if(!g.busy){g.entry.frames=[];g.entry.width=g.entry.height=0;el('graphicsLogo').checked=false;el('graphicsFiles').value='';graphicsPreview();}};
  el('graphicsSave').onclick=graphicsSave;
  graphicsBindPointer();graphicsSelectRegion(g.selected);
}
function graphicsClamp(v,lo,hi){return Math.max(lo,Math.min(hi,Math.round(Number(v)||0)));}
function graphicsNormalizeRect(r){
  const w=graphicsClamp(r.w,1,50),h=graphicsClamp(r.h,1,50);
  return {x:graphicsClamp(r.x,0,100-w),y:graphicsClamp(r.y,0,100-h),w,h};
}
function graphicsReadRect(p){
  const r={};for(const k of ['x','y','w','h'])r[k]=Number(document.getElementById(p+k).value);
  return graphicsNormalizeRect(r);
}
function graphicsWriteRect(p,r){
  r=graphicsNormalizeRect(r);
  for(const k of ['x','y','w','h'])document.getElementById(p+k).value=r[k];
  graphicsPreview();
}
function graphicsSelectRegion(k){
  const g=graphicsEditor;if(!g)return;g.selected=k;
  for(const q of ['L','R'])document.getElementById('graphicsSelect'+q).setAttribute('aria-pressed',String(q===k));
  document.getElementById(k==='L'?'graphicsLogoPanel':'graphicsRemovePanel').open=true;
  graphicsPreview();
}
function graphicsCorners(r){
  return [{x:r.x,y:r.y,corner:'nw'},{x:r.x+r.w,y:r.y,corner:'ne'},
    {x:r.x,y:r.y+r.h,corner:'sw'},{x:r.x+r.w,y:r.y+r.h,corner:'se'}];
}
function graphicsHit(p,r,tolX,tolY){
  for(const q of graphicsCorners(r))if(Math.abs(p.x-q.x)<=tolX&&Math.abs(p.y-q.y)<=tolY)return q.corner;
  return p.x>=r.x&&p.x<=r.x+r.w&&p.y>=r.y&&p.y<=r.y+r.h?'move':'';
}
function graphicsDragRect(r,action,dx,dy){
  if(action==='move')return {x:graphicsClamp(r.x+dx,0,100-r.w),y:graphicsClamp(r.y+dy,0,100-r.h),w:r.w,h:r.h};
  let x=r.x,y=r.y,right=r.x+r.w,bottom=r.y+r.h;
  if(action.includes('w'))x=graphicsClamp(x+dx,Math.max(0,right-50),right-1);
  if(action.includes('e'))right=graphicsClamp(right+dx,x+1,Math.min(100,x+50));
  if(action.includes('n'))y=graphicsClamp(y+dy,Math.max(0,bottom-50),bottom-1);
  if(action.includes('s'))bottom=graphicsClamp(bottom+dy,y+1,Math.min(100,y+50));
  return {x,y,w:right-x,h:bottom-y};
}
function graphicsBindPointer(){
  const g=graphicsEditor,c=document.getElementById('graphicsPreview');
  const point=e=>{const b=c.getBoundingClientRect();return {x:(e.clientX-b.left)*100/b.width,y:(e.clientY-b.top)*100/b.height};};
  const hit=e=>{
    const p=point(e),b=c.getBoundingClientRect(),tolX=9*100/b.width,tolY=9*100/b.height;
    // Active region first: overlapping logo and mask remain independently selectable.
    for(const k of [g.selected,g.selected==='L'?'R':'L']){
      if(k!==g.selected&&!document.getElementById(k==='L'?'graphicsLogo':'graphicsRemove').checked)continue;
      const r=graphicsReadRect('graphics'+k),action=graphicsHit(p,r,tolX,tolY);
      if(action)return {k,r,action,p};
    }
    return null;
  };
  const cursor=a=>a==='move'?'move':(a==='nw'||a==='se'?'nwse-resize':(a?'nesw-resize':'default'));
  c.onpointerdown=e=>{
    if(e.button!==0||g.busy)return;
    const h=hit(e);if(!h)return;
    e.preventDefault();graphicsSelectRegion(h.k);g.drag={...h,pointer:e.pointerId};
    c.setPointerCapture(e.pointerId);c.style.cursor=cursor(h.action);
  };
  c.onpointermove=e=>{
    const d=g.drag;
    if(!d){const h=hit(e);c.style.cursor=cursor(h?.action);return;}
    if(e.pointerId!==d.pointer)return;
    const p=point(e);graphicsWriteRect('graphics'+d.k,graphicsDragRect(d.r,d.action,p.x-d.p.x,p.y-d.p.y));
  };
  const done=e=>{if(g.drag&&e.pointerId===g.drag.pointer){g.drag=null;c.style.cursor='default';}};
  c.onpointerup=done;c.onpointercancel=done;c.onlostpointercapture=done;
}
function graphicsPreview(){
  const g=graphicsEditor,c=document.getElementById('graphicsPreview');
  if(!g||!c)return;
  const e=g.entry,ctx=c.getContext('2d'),l=graphicsText;
  ctx.clearRect(0,0,c.width,c.height);
  ctx.fillStyle='#263447';ctx.fillRect(0,0,c.width,c.height);
  ctx.strokeStyle='#3a4b60';ctx.lineWidth=1;
  for(let i=10;i<100;i+=10){ctx.beginPath();ctx.moveTo(i*c.width/100,0);ctx.lineTo(i*c.width/100,c.height);ctx.moveTo(0,i*c.height/100);ctx.lineTo(c.width,i*c.height/100);ctx.stroke();}
  const p=r=>[r.x*c.width/100,r.y*c.height/100,r.w*c.width/100,r.h*c.height/100];
  const r=graphicsReadRect('graphicsR'),a=graphicsReadRect('graphicsL');
  const enabledR=document.getElementById('graphicsRemove').checked,enabledL=document.getElementById('graphicsLogo').checked;
  if(enabledR){ctx.fillStyle='#783c4a';ctx.fillRect(...p(r));}
  if(enabledL&&e.frames.length&&e.width&&e.height){
    const raw=Uint8ClampedArray.from(atob(e.frames[0].rgba),ch=>ch.charCodeAt(0));
    const tmp=document.createElement('canvas');tmp.width=e.width;tmp.height=e.height;
    tmp.getContext('2d').putImageData(new ImageData(raw,e.width,e.height),0,0);
    ctx.globalAlpha=graphicsClamp(document.getElementById('graphicsOpacity').value,0,100)/100;
    ctx.drawImage(tmp,...p(a));ctx.globalAlpha=1;
  }
  const outline=(k,q,enabled)=>{
    if(!enabled&&g.selected!==k)return;
    const active=g.selected===k,color=k==='R'?'#ff8181':'#7dd1ff';
    ctx.strokeStyle=color;ctx.lineWidth=active?2:1;ctx.setLineDash(enabled?[]:[5,4]);ctx.strokeRect(...p(q));ctx.setLineDash([]);
    if(active){
      for(const h of graphicsCorners(q)){
        const x=h.x*c.width/100,y=h.y*c.height/100;
        ctx.fillStyle='#111923';ctx.fillRect(x-5,y-5,10,10);
        ctx.strokeStyle=color;ctx.strokeRect(x-5,y-5,10,10);
      }
    }
  };
  for(const k of [g.selected==='R'?'L':'R',g.selected])outline(k,k==='L'?a:r,k==='L'?enabledL:enabledR);
  document.getElementById('graphicsFileStatus').textContent=e.frames.length?
    e.width+' × '+e.height+' · '+e.frames.length+' '+l('кадр(ов)','frame(s)','kadar(a)','Bild(er)'):l('Логотип не загружен','No logo loaded','Logotip nije učitan','Kein Logo geladen');
}
function graphicsBase64(bytes){
  let text='';for(let i=0;i<bytes.length;i+=8192)text+=String.fromCharCode(...bytes.subarray(i,i+8192));return btoa(text);
}
async function graphicsImport(files){
  const g=graphicsEditor,l=graphicsText;
  if(!g||g.busy||!files.length)return;
  const status=document.getElementById('graphicsStatus'),save=document.getElementById('graphicsSave'),picker=document.getElementById('graphicsStream');
  g.busy=true;save.disabled=picker.disabled=true;
  status.textContent=l('Загрузка…','Importing…','Učitavanje…','Import läuft…');
  try{
    if(files.length>60||files.reduce((n,f)=>n+f.size,0)>16*1024*1024)throw Error(l('Слишком много кадров или большой файл','Too many frames or large file','Previše kadrova ili velika datoteka','Zu viele Bilder oder große Datei'));
    const gif=files.length===1&&(/\.gif$/i.test(files[0].name)||files[0].type==='image/gif');
    let result;
    if(gif){
      if(files[0].size>4*1024*1024)throw Error(l('GIF превышает 4 МиБ','GIF exceeds 4 MiB','GIF prelazi 4 MiB','GIF überschreitet 4 MiB'));
      result=await fetchJson('/api/graphics/import-gif',{method:'POST',headers:{'Content-Type':'application/octet-stream','X-Requested-With':'DVBStreamer5'},body:files[0]},60000);
      if(result.result!=='ok'||!Array.isArray(result.frames)||!result.frames.length)throw Error(result.error||'GIF import failed');
    }else{
      files.sort((a,b)=>a.name.localeCompare(b.name,undefined,{numeric:true}));
      const frames=[];let width=0,height=0;
      const canvas=document.createElement('canvas'),ctx=canvas.getContext('2d',{willReadFrequently:true});
      for(let i=0;i<files.length;i++){
        if(!/\.(png|jpe?g)$/i.test(files[i].name))throw Error('PNG / JPEG only');
        const image=await createImageBitmap(files[i]);
        try{
          const w=image.width,h=image.height,n=files.length;
          if(w<1||h<1||w>4096||h>4096)throw Error('Unsupported image dimensions');
          if(i===0){
            const scale=Math.min(1,512/w,256/h,Math.sqrt(524288/(4*n*w*h)));
            width=Math.max(1,Math.floor(w*scale));height=Math.max(1,Math.floor(h*scale));
            while(width*height*4*n>524288){if(width>=height)width--;else height--;}
            canvas.width=width;canvas.height=height;
          }
          ctx.clearRect(0,0,width,height);ctx.drawImage(image,0,0,width,height);
          const ms=graphicsClamp(document.getElementById('graphicsFrameMs').value,20,10000);
          frames.push({ms,rgba:graphicsBase64(ctx.getImageData(0,0,width,height).data)});
        }finally{image.close();}
      }
      result={width,height,frames};
    }
    if(graphicsEditor!==g||!document.getElementById('graphicsPreview'))return;
    Object.assign(g.entry,{width:result.width,height:result.height,frames:result.frames});
    document.getElementById('graphicsLogo').checked=true;graphicsSelectRegion('L');
    status.textContent=l('Загружено. Настройте расположение и сохраните.','Imported. Adjust placement and save.','Učitano. Podesite položaj i spremite.','Importiert. Position anpassen und speichern.');
  }catch(e){status.textContent=e.message||String(e);}
  finally{g.busy=false;save.disabled=picker.disabled=false;}
}
async function graphicsSave(){
  const g=graphicsEditor;if(!g||g.busy)return;
  const e=g.entry,el=id=>document.getElementById(id),status=el('graphicsStatus'),button=el('graphicsSave');
  Object.assign(e,{logo_enabled:el('graphicsLogo').checked,remove_enabled:el('graphicsRemove').checked,
    logo_rect:graphicsReadRect('graphicsL'),remove_rect:graphicsReadRect('graphicsR'),opacity:Number(el('graphicsOpacity').value)});
  g.busy=true;button.disabled=true;el('graphicsStream').disabled=true;
  try{
    const reply=await fetchJson('/api/graphics/save',{method:'POST',headers:{'Content-Type':'application/json','X-Requested-With':'DVBStreamer5'},body:JSON.stringify(e)},15000);
    if(reply.result!=='ok')throw Error(reply.error||'Save failed');
    g.data.entries=g.data.entries.filter(x=>x.stream_id!==e.stream_id).concat([e]);
    status.textContent=graphicsText('Сохранено','Saved','Spremljeno','Gespeichert');
  }catch(e){status.textContent=e.message||String(e);}
  finally{g.busy=false;button.disabled=false;const picker=el('graphicsStream');if(picker)picker.disabled=false;}
}

async function openTickerModal() {
  closeTickerModal();
  try {
    const response=await fetch('/api/tickers',{credentials:'same-origin'});
    if(!response.ok)throw new Error('HTTP '+response.status);
    const data=await response.json();
    if(!Array.isArray(data.streams)||!data.streams.length) {
      alert(tickerWord('Сначала добавьте канал','Create a channel first'));return;
    }
    // Loading a settings template does not implicitly check a channel:
    // only explicit checkbox selections receive batch edits.
    tickerEditor={entries:Array.isArray(data.entries)?data.entries:[],
      streams:data.streams,fonts:Array.isArray(data.fonts)?data.fonts:[],selected:'',
      checkedIds:new Set(),search:'',dirty:false};
    const fontOptions='<option value="">'+tickerWord('Системный по умолчанию','System default','Zadani font')+'</option>'+
      tickerEditor.fonts.map(function(f){
        return '<option value="'+tickerEsc(f.file)+'">'+tickerEsc(f.name)+'</option>';
      }).join('');
    const lbl=function(ru,en,hr){return tickerWord(ru,en,hr)};
    const render=document.createElement('div');
    render.id='tickerOverlayModal';
    render.style.cssText='position:fixed;inset:0;z-index:230000;background:#020915d9;display:flex;align-items:center;justify-content:center;padding:8px';
    render.innerHTML=
      '<section role="dialog" aria-modal="true" style="width:min(850px,100%);max-height:95vh;overflow:auto;background:#162235;color:#e9f0fa;border:1px solid #40536b;border-radius:14px;padding:18px;box-sizing:border-box">'+
      '<div style="display:flex;justify-content:space-between;align-items:center;gap:10px">'+
      '<h2 style="margin:0">'+lbl('Бегущая строка','Scrolling ticker','Pokretni tekst')+'</h2>'+
      '<button type="button" onclick="closeTickerModal()">✕</button></div>'+
      '<p style="font-size:12px;opacity:.75">'+lbl('Включение и отключение выполняется без перезапуска плитки. При первом включении на GPU zero-copy возможна короткая пауза видео. Для наложения нужно видеотранскодирование.','Enable/disable without tile restart. First activation on GPU zero-copy can briefly pause video while switching decode paths. Video transcoding is required.','Raspored koristi lokalno vrijeme poslužitelja. Potrebno je transkodiranje videa.')+'</p>'+
      (data.available?'':'<p style="color:#ffc674">'+lbl('На сервере отсутствует поддержка FreeType — установите libfreetype-dev и пересоберите программу.','FreeType support missing; install libfreetype-dev and rebuild.','Nedostaje FreeType.')+'</p>')+
      '<div id="tickerChannelPicker" class="ticker-channel-picker">'+
      '<button type="button" id="tickerChannelToggle" class="button-secondary ticker-channel-toggle" aria-expanded="false" aria-controls="tickerChannelDropdown" onclick="tickerToggleChannels()">'+
      lbl('Выбрать каналы','Select channels','Odaberi kanale')+' <span id="tickerSelectedCount">(0)</span> ▾</button>'+
      '<div id="tickerChannelDropdown" class="ticker-channel-dropdown" hidden>'+
      '<div class="ticker-channel-tools">'+
      '<input id="tickerChannelSearch" type="search" oninput="tickerSearchChannels(this.value)" placeholder="'+lbl('Поиск каналов','Search channels','Pretraži kanale')+'">'+
      '<div style="display:flex;gap:6px">'+
      '<button type="button" onclick="tickerSelectAll(true)">'+lbl('Все','All','Svi')+'</button>'+
      '<button type="button" onclick="tickerSelectAll(false)">'+lbl('Снять','Clear','Poništi')+'</button></div></div>'+
      '<div class="ticker-channel-list" id="tickerChannelList"></div>'+
      '<p class="ticker-picker-hint">'+lbl('Отметьте каналы галочками. «Ред.» загружает настройки канала для редактирования, но не выбирает его автоматически.','Check channels to apply settings. Edit loads a channel template without selecting it.','Označite kanale; Uredi učitava postavke kanala.')+'</p>'+
      '</div></div>'+

      '<div class="ticker-main-grid">'+
      '<div class="ticker-current-template">'+lbl('Редактируем настройки: ','Editing settings: ','Uređivanje postavki: ')+
      '<strong id="tickerCurrentTemplate"></strong></div>'+
      '<label class="ticker-setting">'+lbl('Шрифт','Font','Font')+'<select id="tickerFont" style="width:100%">'+fontOptions+'</select></label>'+
      '</div>'+
      '<p id="tickerChannelHint" style="color:#ffc674;font-size:12px"></p>'+
      '<label class="ticker-enable-row">'+
      '<input id="tickerEnabled" type="checkbox" checked>'+
      '<strong>'+lbl('Бегущая строка включена','Enable scrolling ticker','Uključi pokretni tekst')+'</strong>'+
      '<small style="opacity:.7">'+lbl('Выключение сохраняет текст и интервалы','Disabling retains text and intervals','Isključivanje čuva tekst i intervale')+'</small></label>'+
      '<div class="ticker-text-section"><label for="tickerText">'+lbl('Текст','Text','Tekst')+'</label>'+
      '<div class="ticker-upload-row">'+
      '<button type="button" onclick="document.getElementById(\'tickerFileInput\').click()">↥ '+lbl('Загрузить TXT / DOCX','Import TXT / DOCX','Uvezi TXT / DOCX')+'</button>'+
      '<input id="tickerFileInput" type="file" accept=".txt,.docx,text/plain,application/vnd.openxmlformats-officedocument.wordprocessingml.document" hidden onchange="tickerImportFile(this.files[0])">'+
      '<span class="ticker-file-status" id="tickerFileStatus"></span></div>'+
      '<textarea id="tickerText" rows="3" maxlength="8192" style="width:100%;box-sizing:border-box" placeholder="'+lbl('Текст бегущей строки','Ticker text','Tekst')+'"></textarea></div>'+
      '<div class="ticker-settings-grid">'+
      '<label class="ticker-setting ticker-speed-setting">'+lbl('Скорость движения, пикселей в секунду','Scroll speed, pixels per second','Brzina pomicanja, px/s')+
      '<div style="display:flex;align-items:center;gap:9px;min-width:0">'+
      '<input id="tickerSpeedSlider" type="range" min="0" max="'+(tickerSpeedSteps.length-1)+'" step="1" value="'+tickerSpeedSteps.indexOf(40)+'" style="flex:1;min-width:70px;accent-color:#1f8bff">'+
      '<select id="tickerSpeed" style="width:115px;flex:none">'+tickerSpeedSteps.map(speed=>
        '<option value="'+speed+'"'+(speed===40?' selected':'')+'>'+speed+' px/s</option>').join('')+'</select></div>'+
      '<small id="tickerSpeedHint" style="opacity:.7">'+lbl('Ступени скорости • 10–40 пикс./с для плавного PAL 25 FPS','Speed steps • 10–40 px/s for smooth PAL 25 FPS','Koraci brzine • 10–40 px/s za 25 FPS')+'</small></label>'+
      '<label class="ticker-setting">'+lbl('Размер шрифта','Font size','Veličina fonta')+'<input id="tickerFontSize" type="number" min="12" max="96" value="32" style="width:100%"></label>'+
      '<label class="ticker-setting">'+lbl('Цвет текста','Text color','Boja teksta')+'<input id="tickerForeground" type="color" value="#ffffff" style="width:100%"></label>'+
      '<label class="ticker-setting">'+lbl('Цвет подложки','Background color','Boja podloge')+'<input id="tickerBackground" type="color" value="#000000" style="width:100%"></label>'+
      '<label class="ticker-setting">'+lbl('Непрозрачность подложки, %','Background opacity, %','Neprozirnost, %')+
      '<input id="tickerOpacity" type="range" min="0" max="100" value="70" oninput="document.getElementById(\'tickerOpacityValue\').textContent=this.value+\'%\'" style="width:100%"><span id="tickerOpacityValue">70%</span></label>'+
      '</div>'+
      '<div class="ticker-position-row">'+
      '<strong>'+lbl('Положение строки','Ticker position','Položaj teksta')+'</strong>'+
      '<button type="button" onclick="tickerMove(10)" aria-label="'+lbl('Поднять строку','Raise ticker','Podigni tekst')+'">↑</button>'+
      '<button type="button" onclick="tickerMove(-10)" aria-label="'+lbl('Опустить строку','Lower ticker','Spusti tekst')+'">↓</button>'+
      '<span id="tickerOffsetLabel"></span>'+
      '<input type="hidden" id="tickerOffset" value="0"></div>'+
      '<div style="background:#06111b;height:125px;position:relative;overflow:hidden;border:1px solid #506075;border-radius:6px" id="tickerPreview">'+
      '<div id="tickerPreviewBand" style="position:absolute;left:0;right:0;bottom:0;white-space:nowrap;padding:3px 8px;overflow:hidden"><span id="tickerPreviewText"></span></div></div>'+
      '<h3 style="margin:14px 0 6px">'+lbl('Временные интервалы','Time intervals','Vremenski intervali')+'</h3>'+
      '<div id="tickerWindows"></div>'+
      '<button type="button" class="ticker-add-interval" onclick="tickerAddInterval()">+ '+lbl('Добавить интервал','Add interval','Dodaj interval')+'</button>'+
      '<p style="font-size:12px;opacity:.75">'+lbl('Пустое расписание отключает строку. Одинаковые начало и конец — круглосуточно в выбранные дни. Поддерживаются интервалы через полночь.','An empty schedule disables the ticker. Equal start/end means full day; overnight intervals are supported.','Prazan raspored isključuje tekst.')+'</p>'+
      '<p id="tickerSaveStatus" style="color:#ffcb8b"></p>'+
      '<div class="ticker-action-row">'+
      '<button type="button" onclick="closeTickerModal()">'+lbl('Отмена','Cancel','Odustani')+'</button>'+
      '<button type="button" id="tickerSaveButton" class="button-primary" onclick="tickerSave()">'+lbl('Сохранить выбранные','Save selected','Spremi odabrano')+'</button></div>'+
      '</section>';
    render.addEventListener('mousedown',function(event){if(event.target===render)closeTickerModal();});
    document.body.append(render);
    ['tickerText','tickerSpeed','tickerSpeedSlider','tickerFontSize','tickerForeground','tickerBackground','tickerOpacity','tickerFont','tickerEnabled']
      .forEach(function(id){document.getElementById(id).addEventListener('input',function(){
        if(id==='tickerSpeedSlider')
          tickerSetSpeed(tickerSpeedSteps[Math.max(0,Math.min(tickerSpeedSteps.length-1,Number(this.value)))]);
        if(id==='tickerSpeed')
          tickerSetSpeed(this.value);
        tickerEditor.dirty=true;
        tickerPreviewUpdate();
      });});
    tickerSwitch(data.streams[0].id);
    tickerRenderChannels();
    render.addEventListener('click',function(event){
      if (!event.target.closest('.ticker-channel-picker')) tickerCloseChannels();
    });
  }catch(e){alert(tickerWord('Ошибка загрузки бегущей строки: ','Unable to load ticker: ')+e.message);}
}
function tickerDefault() {
  return {stream_id:tickerEditor.selected,enabled:true,text:'',font_file:'',font_size:32,speed:40,
    foreground:'#ffffff',background:'#000000',background_opacity:70,offset_px:0,
    windows:[{start:'00:00',end:'00:00',days:[1,2,3,4,5,6,7]}]};
}
function tickerSwitch(id) {
  if(!tickerEditor)return;
  if(tickerEditor.selected && tickerEditor.dirty && !confirm(tickerWord('Отменить несохранённые изменения шаблона?','Discard unsaved template changes?'))){
    return;
  }
  // Editing a template is independent from selecting broadcast channels.
  tickerEditor.selected=id;
  tickerEditor.dirty=false;
  const editingChannel=tickerEditor.streams.find(s=>s.id===id);
  document.getElementById('tickerCurrentTemplate').textContent=
    editingChannel ? (editingChannel.name||editingChannel.id) : id;
  const entry=tickerEditor.entries.find(function(e){return e.stream_id===id;})||tickerDefault();
  const val=function(field,value){document.getElementById(field).value=value;};
  val('tickerText',entry.text||'');
  document.getElementById('tickerEnabled').checked=entry.enabled!==false;
  val('tickerFont',entry.font_file||'');
  val('tickerFontSize',entry.font_size==null?32:entry.font_size);
  tickerSetSpeed(entry.speed==null?40:entry.speed);
  val('tickerForeground',entry.foreground||'#ffffff');
  val('tickerBackground',entry.background||'#000000');
  val('tickerOpacity',entry.background_opacity==null?70:entry.background_opacity);
  val('tickerOffset',entry.offset_px||0);
  document.getElementById('tickerWindows').innerHTML='';
  (entry.windows||[]).forEach(tickerAddInterval);
  const s=tickerEditor.streams.find(function(x){return x.id===id;});
  const warn=!s.transcode_enabled||s.video_codec==='copy'?
    tickerWord('Наложение не работает в режиме passthrough: включите транскодирование видео в настройках этого канала.','Passthrough cannot burn-in graphics: enable video transcoding for this channel.'):
    (s.video_decoder==='nvidia_hw'?tickerWord('Декодер NVIDIA HW zero-copy не поддерживает CPU-наложение. Выберите FFmpeg или Auto и перезапустите эту плитку.','NVIDIA HW zero-copy cannot burn in CPU text. Choose FFmpeg or Auto and restart this tile.'):'');
  document.getElementById('tickerChannelHint').textContent=warn;
  tickerPreviewUpdate();
  tickerRenderChannels();
}
function tickerMove(delta) {
  const el=document.getElementById('tickerOffset');
  el.value=Math.max(0,Math.min(2160,Number(el.value||0)+delta));
  tickerEditor.dirty=true;
  tickerPreviewUpdate();
}
function tickerPreviewUpdate() {
  if(!tickerEditor)return;
  const offset=Number(document.getElementById('tickerOffset').value||0);
  const label=document.getElementById('tickerOffsetLabel');
  label.textContent=tickerWord('Отступ снизу: ','Bottom offset: ')+offset+' px';
  document.getElementById('tickerPreview').classList.toggle('ticker-preview-disabled',!document.getElementById('tickerEnabled').checked);
  const band=document.getElementById('tickerPreviewBand');
  const bg=document.getElementById('tickerBackground').value;
  const fg=document.getElementById('tickerForeground').value;
  const opacity=Number(document.getElementById('tickerOpacity').value||0)/100;
  const rgb=parseInt(bg.slice(1),16);
  band.style.backgroundColor='rgba('+((rgb>>16)&255)+','+((rgb>>8)&255)+','+(rgb&255)+','+opacity+')';
  band.style.color=fg;
  band.style.fontSize=Math.max(11,Math.min(27,Number(document.getElementById('tickerFontSize').value||32)*.52))+'px';
  band.style.bottom=Math.min(95,offset/11)+'px';
  const speed=Number(document.getElementById('tickerSpeed').value)||40;
  const previewText=document.getElementById('tickerPreviewText');
  const content=document.getElementById('tickerText').value||tickerWord('Пример бегущей строки','Ticker preview');
  previewText.textContent=content.length>220?content.slice(0,220)+'…':content;
  // A real moving preview: its duration follows the same px/s speed control.
  // Limit the preview text length to keep large DOCX imports responsive.
  previewText.style.animation='none';
  previewText.style.setProperty('--ticker-preview-start',band.clientWidth+'px');
  const duration=Math.max(1,(band.clientWidth+previewText.scrollWidth)/Math.max(5,speed));
  previewText.style.animation='ticker-preview-flow '+duration.toFixed(2)+'s linear infinite';
  document.getElementById('tickerOpacityValue').textContent=Math.round(opacity*100)+'%';
  document.getElementById('tickerSpeedHint').textContent=
    speed+' '+tickerWord('пикс./с','px/s')+' • '+
    (speed/25).toFixed(2)+' '+tickerWord('пикс./кадр при 25 FPS','px/frame at 25 FPS')+
    ' • '+tickerWord('10–40 рекомендуется','10–40 recommended','preporuka 10–40');
}
function tickerAddInterval(windowValue) {
  const v=windowValue && windowValue.days?windowValue:
    {start:'00:00',end:'00:00',days:[1,2,3,4,5,6,7]};
  const wrap=document.createElement('div');
  wrap.className='tickerInterval';
  wrap.style.cssText='border:1px solid #42516a;padding:8px;margin:6px 0;border-radius:7px';
  const l=tickerWord;
  const days=[l('Пн','Mon','Pon'),l('Вт','Tue','Uto'),l('Ср','Wed','Sri'),
    l('Чт','Thu','Čet'),l('Пт','Fri','Pet'),l('Сб','Sat','Sub'),l('Вс','Sun','Ned')];
  wrap.innerHTML=
    '<div class="ticker-interval-fields">'+
    '<label class="ticker-interval-enabled"><input class="tickerWindowEnabled" type="checkbox" '+
      (v.enabled===false?'':'checked')+'>'+l('Активен','Enabled','Aktivan')+'</label>'+
    '<label class="ticker-setting">'+l('Начало','Start','Početak')+'<input class="tickerBegin" type="time" value="'+tickerEsc(v.start)+'"></label>'+
    '<label class="ticker-setting">'+l('Конец','End','Kraj')+'<input class="tickerEnd" type="time" value="'+tickerEsc(v.end)+'"></label>'+
    '<button type="button" onclick="this.closest(\'.tickerInterval\').remove();tickerEditor.dirty=true">'+l('Удалить','Delete','Izbriši')+'</button></div>'+
    '<div class="ticker-interval-days">'+
    days.map(function(name,i){const d=i+1;return '<label class="ticker-day-label">'+
      '<input type="checkbox" class="tickerDay" data-day="'+d+'" '+
      ((v.days||[]).includes(d)?'checked':'')+'>'+name+'</label>';}).join('')+
    '</div>';
  wrap.addEventListener('input',function(){tickerEditor.dirty=true;});
  wrap.addEventListener('change',function(){tickerEditor.dirty=true;});
  document.getElementById('tickerWindows').append(wrap);
  if(!windowValue)tickerEditor.dirty=true;
}
function tickerCollect() {
  if(!tickerEditor||!tickerEditor.selected)return;
  const id=tickerEditor.selected;
  const text=document.getElementById('tickerText').value;
  tickerEditor.entries=tickerEditor.entries.filter(function(e){return e.stream_id!==id;});
  if(!text.trim())return;
  const windows=Array.from(document.querySelectorAll('#tickerWindows .tickerInterval')).map(function(node){
    return {enabled:node.querySelector('.tickerWindowEnabled').checked,
      start:node.querySelector('.tickerBegin').value,
      end:node.querySelector('.tickerEnd').value,
      days:Array.from(node.querySelectorAll('.tickerDay:checked')).map(function(d){return Number(d.dataset.day);})};
  });
  tickerEditor.entries.push({stream_id:id,enabled:document.getElementById('tickerEnabled').checked,
    text:text,font_file:document.getElementById('tickerFont').value,
    font_size:Number(document.getElementById('tickerFontSize').value),
    speed:Number(document.getElementById('tickerSpeed').value),
    foreground:document.getElementById('tickerForeground').value,
    background:document.getElementById('tickerBackground').value,
    background_opacity:Number(document.getElementById('tickerOpacity').value),
    offset_px:Number(document.getElementById('tickerOffset').value),
    windows:windows});
}
async function tickerSave() {
  if(!tickerEditor||tickerEditor.saving)return;
  const selectedIds=[...tickerEditor.checkedIds];
  if(!selectedIds.length){alert(tickerWord('Отметьте каналы галочками','Select at least one channel'));return;}
  if(selectedIds.length>64){alert(tickerWord('Максимум 64 канала','Maximum 64 channels'));return;}
  if(new TextEncoder().encode(document.getElementById('tickerText').value).length>8192){
    alert(tickerWord('Максимальный размер текста — 8192 байта UTF-8','Maximum ticker text is 8192 UTF-8 bytes'));
    return;
  }
  if(!document.getElementById('tickerText').value.trim() && !confirm(tickerWord(
    'Удалить строку у всех отмеченных каналов?',
    'Remove ticker from all checked channels?')))return;
  const originalEntries=tickerEditor.entries.filter(e=>!tickerEditor.checkedIds.has(e.stream_id));
  tickerCollect();
  const template=tickerEditor.entries.find(e=>e.stream_id===tickerEditor.selected);
  const entries=template
    ? originalEntries.concat(selectedIds.map(id=>({...template,stream_id:id,
        windows:(template.windows||[]).map(w=>({...w,days:[...(w.days||[])]}))})))
    : originalEntries;
  const status=document.getElementById('tickerSaveStatus');
  const activeEditor=tickerEditor;
  const saveButton=document.getElementById('tickerSaveButton');
  activeEditor.saving=true;
  if(saveButton){saveButton.disabled=true;saveButton.setAttribute('aria-busy','true');}
  status.textContent=tickerWord('Сохранение...','Saving...');
  try {
    const response=await fetch('/api/tickers/save',{method:'POST',credentials:'same-origin',
      headers:{'Content-Type':'application/json'},
      body:JSON.stringify({entries})});
    const reply=await response.json();
    if(!response.ok||reply.error)throw new Error(reply.error||('HTTP '+response.status));
    closeTickerModal();
    alert(tickerWord('Настройки сохранены для отмеченных каналов: ','Saved to selected channels: ')+selectedIds.length+'. '+
      tickerWord('Изменения применены без перезапуска плиток. При переходе с GPU zero-copy на программный путь возможна краткая пауза видео.','Updated without tile restart; first GPU zero-copy to I420 switch may briefly pause video.'));
  }catch(e){status.textContent=tickerWord('Ошибка: ','Error: ')+e.message;}
  finally {
    activeEditor.saving=false;
    if(tickerEditor===activeEditor && saveButton){saveButton.disabled=false;saveButton.removeAttribute('aria-busy');}
  }
}


// V321: search, bulk checkbox selection and local TXT/DOCX import.

function tickerToggleChannels(){
  const panel=document.getElementById('tickerChannelDropdown');
  const button=document.getElementById('tickerChannelToggle');
  if(!panel||!button)return;
  panel.hidden=!panel.hidden;
  button.setAttribute('aria-expanded',String(!panel.hidden));
  if(!panel.hidden)document.getElementById('tickerChannelSearch')?.focus();
}
function tickerCloseChannels(){
  const panel=document.getElementById('tickerChannelDropdown');
  const button=document.getElementById('tickerChannelToggle');
  if(panel)panel.hidden=true;
  if(button)button.setAttribute('aria-expanded','false');
}
function tickerRenderChannels(){
  if(!tickerEditor)return;
  const root=document.getElementById('tickerChannelList');
  const search=(tickerEditor.search||'').toLocaleLowerCase();
  const frag=document.createDocumentFragment();
  tickerEditor.streams.filter(s=>String(s.name||s.id).toLocaleLowerCase().includes(search)).forEach(s=>{
    const row=document.createElement('div');row.className='ticker-channel-option';
    const label=document.createElement('label');label.className='ticker-channel-check';
    const input=document.createElement('input');input.type='checkbox';input.value=s.id;
    input.checked=tickerEditor.checkedIds.has(s.id);
    input.addEventListener('change',()=>{
      if(input.checked)tickerEditor.checkedIds.add(s.id);
      else tickerEditor.checkedIds.delete(s.id);
      tickerSelectedCount();
    });
    const title=document.createElement('span');title.textContent=s.name||s.id;title.title=s.name||s.id;
    label.append(input,title);
    const edit=document.createElement('button');edit.type='button';
    edit.className='ticker-channel-edit';edit.textContent=tickerWord('Ред.','Edit','Uredi');
    edit.title=tickerWord('Загрузить настройки для редактирования','Load these settings for editing');
    edit.addEventListener('click',()=>{
      tickerSwitch(s.id);
      if(tickerEditor.selected===s.id)tickerCloseChannels();
    });
    row.append(label,edit);frag.append(row);
  });
  root.replaceChildren(frag);tickerSelectedCount();
}
function tickerSelectedCount(){
  if(!tickerEditor)return;
  const count=tickerEditor.checkedIds.size;
  document.getElementById('tickerSelectedCount').textContent=
    '('+count+'/'+tickerEditor.streams.length+')';
}
function tickerSearchChannels(value){
  if(!tickerEditor)return;
  tickerEditor.search=String(value||'');tickerRenderChannels();
}
function tickerSelectAll(select){
  if(!tickerEditor)return;
  const search=(tickerEditor.search||'').toLocaleLowerCase();
  tickerEditor.streams.filter(s=>String(s.name||s.id).toLocaleLowerCase().includes(search)).forEach(s=>{
    if(select)tickerEditor.checkedIds.add(s.id);
    else tickerEditor.checkedIds.delete(s.id);
  });
  tickerRenderChannels();
}
function tickerImportedText(text,file){
  // A ticker is one moving line: connect document paragraphs with separators.
  const flattened=String(text||'').replace(/\r\n?/g,'\n').split(/\n+/)
    .map(line=>line.replace(/\t/g,' ').trim()).filter(Boolean).join('  •  ');
  if(!flattened)throw Error(tickerWord('В файле нет текста','File contains no text'));
  const encoded=new TextEncoder().encode(flattened);
  const clipped=encoded.length>8192;
  const result=clipped?new TextDecoder().decode(encoded.slice(0,8192)).replace(/\uFFFD$/,''):flattened;
  document.getElementById('tickerText').value=result;
  document.getElementById('tickerFileStatus').textContent=file+(clipped?
    tickerWord(' — начало файла (8192 байта)',' — truncated at 8192 bytes'):'');
  tickerEditor.dirty=true;
  tickerPreviewUpdate();
}
function tickerEncodeBase64(data){
  const u=new Uint8Array(data);let raw='';
  for(let i=0;i<u.length;i+=8192){
    const part=u.subarray(i,i+8192);
    for(let j=0;j<part.length;++j)raw+=String.fromCharCode(part[j]);
  }
  return btoa(raw);
}
async function tickerImportFile(file){
  const field=document.getElementById('tickerFileInput');
  if(field)field.value='';
  if(!file||!tickerEditor)return;
  const status=document.getElementById('tickerFileStatus');
  status.textContent=tickerWord('Чтение...','Reading...');
  try{
    if(file.size>2*1024*1024)throw Error(tickerWord('Файл больше 2 МБ','File exceeds 2 MiB'));
    const extension=String(file.name).split('.').pop().toLowerCase();
    let text='';
    if(extension==='txt'){
      const bytes=new Uint8Array(await file.arrayBuffer());
      if(bytes.length>=2 && bytes[0]===255 && bytes[1]===254)
        text=new TextDecoder('utf-16le').decode(bytes);
      else if(bytes.length>=2 && bytes[0]===254 && bytes[1]===255)
        text=new TextDecoder('utf-16be').decode(bytes);
      else{
        text=new TextDecoder('utf-8').decode(bytes);
        if(text.includes('\uFFFD')){
          try{text=new TextDecoder('windows-1251').decode(bytes);}catch(_e){}
        }
      }
    }else if(extension==='docx'){
      const response=await fetch('/api/tickers/import-docx',{
        method:'POST',credentials:'same-origin',headers:{'Content-Type':'application/json'},
        body:JSON.stringify({base64:tickerEncodeBase64(await file.arrayBuffer())})
      });
      const data=await response.json();
      if(!response.ok||data.error)throw Error(data.error||('HTTP '+response.status));
      text=data.text||'';
    }else throw Error(tickerWord('Поддерживаются TXT и DOCX','Only TXT and DOCX supported'));
    tickerImportedText(text,file.name);
  }catch(e){status.textContent=tickerWord('Ошибка: ','Error: ')+e.message;}
}

</script>
</body>
</html>
)HTML";
    return html;
}
