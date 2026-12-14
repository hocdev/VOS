"""Exercise only the local, disposable Apache fixture. Writes test feedback."""
import json
import sys
import urllib.request as http
from urllib.error import HTTPError
from urllib.parse import urlencode, urlsplit

HOST = 'http://127.0.0.1:18623' if '--aliases' in sys.argv else 'http://127.0.0.1:18622'
ROOT = '/COS_SoftWareCenter/'
seen = set()


def call(route, post=None, expected=200, raw=False):
    path = route if route.startswith('/') else ROOT + route
    if not path.startswith('/images_64/') and not route.startswith(('api.php','software/unknown')):
        resource, sep, query = path.partition('?')
        if '--index' in sys.argv:
            path = resource + '/index.php' + sep + query
        elif '--slash' in sys.argv:
            path = resource + '/' + sep + query
    data = None if post is None else urlencode(post).encode()
    try:
        response = http.urlopen(HOST + path, data=data, timeout=10)
    except HTTPError as exc:
        response = exc
    with response:
        body = response.read()
        assert response.status == expected, (route, response.status, body[:200])
    seen.add(route.split('?')[0])
    if raw or expected != 200:
        return body
    obj = json.loads(body)
    assert obj['success'] and obj['code'] == 200, route
    return obj['result']


assert call('/softcenter-conf-server/getServerConfig')['onlineUrl'] == 'linux.hocdev.com'
assert call('software/checkNet') is True
assert call('api.php')['service'] == 'VOS App Store'
ads = call('software/advertise/queryAllList')
assert ads and all(isinstance(ad['softwareId'], str) for ad in ads)
version = call('software/getRepoVersion', raw=True).decode()
assert version.isdecimal()
for prefix in ['db', 'backupImg']:
    assert call(f'{prefix}/{version}/cdos', raw=True)[:2] == bytes([31,139])
assert call('sendMac_json.action', raw=True) == b'{"result":"success"}'
assert call('category/softwareCategory/queryAllList')
assert call('drive/driveCategory/queryAllList')
for route in ['software/advertise/queryAllList','software/recommend/queryListByType?type=2&pageSize=3']:
    for item in call(route):
        assert call(urlsplit(item['img']).path,raw=True)
groups = call('software/group/queryAllList?type=1&isIndexShow=1')
assert call('software/group/queryDynamicGroup')
gid = groups[0]['id']
assert isinstance(gid,str) and len(gid)==19
for action in ['queryGroupById','queryTop4SoftwareListByGroupId','queryTop6SoftwareListByGroupId',
               'querySoftwareListByGroupId','querySoftwarePageListByGroupId']:
    assert call('software/group/'+action+'?groupId='+gid)
assert len(call('software/hotapp/queryTop6List')) == 6
assert call('software/hotapp/queryAllList')
vlc = next(r for r in call('software/searchSoftware?keyword=vlc')['records'] if r['software']=='vlc')
assert call(urlsplit(vlc['iconPath']).path,raw=True)
sid=vlc['id']
details = call('software/getSoftwareById?softwareId='+sid)
assert details['id']==sid
for record in [vlc, details, *details['relatedList']]:
    assert {'score', 'ratercount', 'star'}.isdisjoint(record)
assert call('software/searchSoftware?keyword=vlc&sort=2') == call('software/searchSoftware?keyword=vlc')
assert call('software/queryPageListByCategoryId?categoryId='+vlc['categoryId'])['records']
assert not call('software/searchSoftware?keyword=zzzzzzzzzzzzzzzzzzzz')['records']
driver=call('drive/driveInfo/searchDrive?keyword=savin')['records'][0]
assert call('drive/driveInfo/queryPageListByCategoryId?categoryId='+driver['categoryId'])['records']
assert call('drive/driveInfo/updateDownloadCount',{'driveId':driver['id']})
assert call('software/updateDownloadCount',{'softwareId':sid})
assert call('software/getSoftwareById?softwareId='+sid)['totalDownloadedCount']==vlc['totalDownloadedCount']+1
assert call('software/comment/add',{'softwareId':sid,'content':'test'})
assert not call('software/comment/getCommentsBySoftwareId?softwareId='+sid)['records']
call('software/comment/updateLikeNum',{'commentId':0},404)
assert call('software/feedback/add',{'content':'test'})
call('software/getSoftwareById?softwareId=abc',expected=400)
call('software/feedback/add',expected=405)
call('software/causer/getUserInfo',expected=501)
call('user/installHistory/getInstallData',expected=501)
call('software/versionLog/getVersionLog')
call('software/unknown',expected=404)
print('OK',len(seen),'paths')
