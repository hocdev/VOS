var _timeout;
var _delay = 3000;

var _lang = ((document.documentElement && document.documentElement.lang) || navigator.language || 'en').toLowerCase();
var _locale = _lang.indexOf('vi') === 0 ? 'vi' : (_lang.indexOf('zh') === 0 ? 'zh' : 'en');

var _i18nMap = {
  vi: {
    '方德安全浏览器': 'Trình duyệt VOS',
    '方德安全浏览器\r焕新升级': 'Trình duyệt VOS\rPhiên bản mới',
    '内核升级到chromium105': 'Nâng cấp nhân Chromium 105',
    '极致性能': 'Hiệu năng vượt trội',
    '上网更快': 'Lướt web nhanh hơn',
    '兼容更强': 'Tương thích mạnh mẽ',
    '支持IE内核': 'Tương thích đa nền tảng',
    '升级专业版 兼容性进一步提升': 'Hiển thị ổn định trên mọi trang web',
    '应用中心全新升级': 'Kho tiện ích mở rộng',
    '支持NPAPI·PPAPI  新增上百款实用插件': 'Hỗ trợ hàng trăm tiện ích hữu ích',
    '视频硬件加速': 'Tăng tốc phần cứng video',
    '高清视频流畅播放  CPU占用率降低60%': 'Phát video HD mượt mà  Giảm 60% CPU',
    '国密算法支持': 'Bảo mật kết nối nâng cao',
    'SM2·SM3·SM4·UKEY·TLCP': 'Mã hóa hiện đại · An toàn dữ liệu',
    '云账号同步': 'Đồng bộ dữ liệu thông minh',
    '一键登录 书签账号永不丢失': 'Lưu giữ dấu trang và cấu hình an toàn'
  },
  en: {
    '方德安全浏览器': 'VOS Browser',
    '方德安全浏览器\r焕新升级': 'VOS Browser\rAll-New Upgrade',
    '内核升级到chromium105': 'Upgraded to Chromium 105',
    '极致性能': 'Peak Performance',
    '上网更快': 'Faster Browsing',
    '兼容更强': 'Better Compatibility',
    '支持IE内核': 'Wide Web Compatibility',
    '升级专业版 兼容性进一步提升': 'Smooth rendering across modern sites',
    '应用中心全新升级': 'Upgraded Extensions',
    '支持NPAPI·PPAPI  新增上百款实用插件': 'Supports hundreds of useful extensions',
    '视频硬件加速': 'Hardware Video Acceleration',
    '高清视频流畅播放  CPU占用率降低60%': 'Smooth HD playback  60% lower CPU',
    '国密算法支持': 'Enhanced Security',
    'SM2·SM3·SM4·UKEY·TLCP': 'Modern encryption · Safer browsing',
    '云账号同步': 'Smart Sync',
    '一键登录 书签账号永不丢失': 'Keep your bookmarks and settings safe'
  },
  zh: {
    '方德安全浏览器': 'VOS 浏览器',
    '方德安全浏览器\r焕新升级': 'VOS 浏览器\r焕新升级'
  }
};

function _localizeLottie(node) {
  if (!node || typeof node !== 'object') return;
  if (Array.isArray(node)) {
    for (var k = 0; k < node.length; k++) _localizeLottie(node[k]);
    return;
  }
  var dict = _i18nMap[_locale] || _i18nMap.en;
  if (typeof node.t === 'string' && Object.prototype.hasOwnProperty.call(dict, node.t)) {
    node.t = dict[node.t];
  }
  for (var key in node) {
    if (Object.prototype.hasOwnProperty.call(node, key)) {
      _localizeLottie(node[key]);
    }
  }
}

var ani_list = [];
for (var i = 0; i <= 6; i++) {
  var div = document.createElement("div");
  div.id = 'container_0' + i;
  div.className = "section";
  document.querySelector("#fp").appendChild(div);
  var ani = bodymovin.loadAnimation({
    container: div,
    renderer: 'svg',
    loop: false,
    autoplay: false,
    path: 'bm/0' + i + '/0' + i + '.json',
  });
  ani.addEventListener('config_ready', function () {
    _localizeLottie(this.animationData);
  }.bind(ani));
  ani.addEventListener('complete', function () {
    clearTimeout(_timeout);
    _timeout = setTimeout(function () {
      fullpage_api.moveSectionDown();
    }, _delay);
  });
  // ani.addEventListener('error', function(error) {
  //   console.log(error)
  // });
  ani_list.push(ani);
}

var ani_bg = bodymovin.loadAnimation({
  container: document.getElementById('container_bg'),
  renderer: 'svg',
  loop: true,
  autoplay: true,
  path: 'bm/bg/bg.json',
});

var fp = new fullpage('#fp', {
  navigation: true,
  navigationPosition: 'right',
  loopBottom: true,
  onLeave: function (origin, destination, direction, trigger) {
    ani_list[origin.index].stop();
  },
  afterLoad: function (origin, destination, direction) {
    clearTimeout(_timeout);
    ani_list[destination.index].play();
  },
});

document.querySelector("#btn_go").addEventListener("click", function() {
  window.location.replace('vosbrowser://newtab');
});
